#define _POSIX_C_SOURCE 200809L

#include "decompiler/explain.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

void tarski_explain_init(TarskiExplainSet *set) {
    if (!set) return;
    memset(set, 0, sizeof(*set));
    snprintf(set->trust_tag, sizeof(set->trust_tag), "%s", TARSKI_EXPLAIN_TRUST_TAG);
}

void tarski_explain_destroy(TarskiExplainSet *set) {
    if (!set) return;
    free(set->executive_overview);
    free(set->semantic_audit);
    for (uint32_t i = 0u; i < set->count; ++i) {
        free(set->entries[i].name);
        free(set->entries[i].level_1_first_principles);
        free(set->entries[i].level_2_conceptual);
        free(set->entries[i].level_3_formal);
    }
    free(set->entries);
    memset(set, 0, sizeof(*set));
}

const TarskiExplainEntry *tarski_explain_find(const TarskiExplainSet *set, const char *name) {
    if (!set || !name) return NULL;
    for (uint32_t i = 0u; i < set->count; ++i) {
        if (set->entries[i].name && strcmp(set->entries[i].name, name) == 0) {
            return &set->entries[i];
        }
    }
    return NULL;
}

static char *read_whole_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz < 0 || sz > 64L * 1024L * 1024L) { fclose(fp); return NULL; }
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(fp); return NULL; }
    size_t n = fread(buf, 1u, (size_t)sz, fp);
    fclose(fp);
    buf[n] = '\0';
    if (out_len) *out_len = n;
    return buf;
}

static char *dup_cstr(const char *s) {
    size_t len = s ? strlen(s) : 0u;
    char *out = (char *)malloc(len + 1u);
    if (!out) return NULL;
    if (len > 0u) memcpy(out, s, len);
    out[len] = '\0';
    return out;
}

static void write_json_str(FILE *fp, const char *s) {
    fputc('"', fp);
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p != '\0'; ++p) {
            unsigned char ch = *p;
            switch (ch) {
                case '"':  fputs("\\\"", fp); break;
                case '\\': fputs("\\\\", fp); break;
                case '\b': fputs("\\b", fp);  break;
                case '\f': fputs("\\f", fp);  break;
                case '\n': fputs("\\n", fp);  break;
                case '\r': fputs("\\r", fp);  break;
                case '\t': fputs("\\t", fp);  break;
                default:
                    if (ch < 0x20u) fprintf(fp, "\\u%04x", (unsigned int)ch);
                    else fputc((int)ch, fp);
                    break;
            }
        }
    }
    fputc('"', fp);
}

static const char *parse_json_string(const char *p, char **out_str) {
    if (!p || *p != '"') return NULL;
    p++;
    size_t cap = 128u;
    size_t len = 0u;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;

    while (*p != '\0' && *p != '"') {
        char ch = *p++;
        if (ch == '\\' && *p != '\0') {
            char esc = *p++;
            switch (esc) {
                case '"':  ch = '"';  break;
                case '\\': ch = '\\'; break;
                case '/':  ch = '/';  break;
                case 'b':  ch = '\b'; break;
                case 'f':  ch = '\f'; break;
                case 'n':  ch = '\n'; break;
                case 'r':  ch = '\r'; break;
                case 't':  ch = '\t'; break;
                case 'u':
                    if (isxdigit((unsigned char)p[0]) && isxdigit((unsigned char)p[1]) &&
                        isxdigit((unsigned char)p[2]) && isxdigit((unsigned char)p[3])) {
                        char hex[5] = { p[0], p[1], p[2], p[3], '\0' };
                        unsigned long cp = strtoul(hex, NULL, 16);
                        p += 4;
                        if (cp < 0x80ul) {
                            ch = (char)cp;
                        } else if (cp < 0x800ul) {
                            if (len + 4u > cap) {
                                cap *= 2u;
                                char *nb = (char *)realloc(buf, cap);
                                if (!nb) { free(buf); return NULL; }
                                buf = nb;
                            }
                            buf[len++] = (char)(0xC0u | (unsigned int)(cp >> 6));
                            ch = (char)(0x80u | (unsigned int)(cp & 0x3Fu));
                        } else {
                            if (len + 5u > cap) {
                                cap *= 2u;
                                char *nb = (char *)realloc(buf, cap);
                                if (!nb) { free(buf); return NULL; }
                                buf = nb;
                            }
                            buf[len++] = (char)(0xE0u | (unsigned int)(cp >> 12));
                            buf[len++] = (char)(0x80u | (unsigned int)((cp >> 6) & 0x3Fu));
                            ch = (char)(0x80u | (unsigned int)(cp & 0x3Fu));
                        }
                    } else {
                        ch = 'u';
                    }
                    break;
                default:
                    ch = esc;
                    break;
            }
        }
        if (len + 2u > cap) {
            cap *= 2u;
            char *nb = (char *)realloc(buf, cap);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        buf[len++] = ch;
    }
    if (*p != '"') {
        free(buf);
        return NULL;
    }
    buf[len] = '\0';
    *out_str = buf;
    return p + 1;
}

static const char *skip_ws(const char *p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
    return p;
}

static const char *find_key_in_range(const char *start, const char *end, const char *key) {
    char pat[128];
    int pn = snprintf(pat, sizeof(pat), "\"%s\"", key);
    if (pn <= 0 || (size_t)pn >= sizeof(pat)) return NULL;
    size_t plen = (size_t)pn;

    const char *p = start;
    while (p < end) {
        if (*p == '"') {
            if ((size_t)(end - p) >= plen && memcmp(p, pat, plen) == 0) {
                const char *q = skip_ws(p + plen);
                if (q < end && *q == ':') {
                    return skip_ws(q + 1);
                }
            }
            p++;
            while (p < end && *p != '"') {
                if (*p == '\\' && p + 1 < end) p += 2;
                else p++;
            }
            if (p < end) p++;
        } else {
            p++;
        }
    }
    return NULL;
}

static bool extract_str_in_range(const char *start, const char *end, const char *key, char **out) {
    const char *v = find_key_in_range(start, end, key);
    if (!v || v >= end || *v != '"') return false;
    return parse_json_string(v, out) != NULL;
}

static bool extract_u32_in_range(const char *start, const char *end, const char *key, uint32_t *out) {
    const char *v = find_key_in_range(start, end, key);
    if (!v || v >= end || !isdigit((unsigned char)*v)) return false;
    unsigned long val = strtoul(v, NULL, 10);
    *out = (uint32_t)val;
    return true;
}

static const char *find_matching_brace(const char *p) {
    if (!p || *p != '{') return NULL;
    int depth = 0;
    bool in_str = false;
    while (*p != '\0') {
        if (in_str) {
            if (*p == '\\' && p[1] != '\0') { p += 2; continue; }
            if (*p == '"') in_str = false;
        } else {
            if (*p == '"') in_str = true;
            else if (*p == '{') depth++;
            else if (*p == '}') {
                depth--;
                if (depth == 0) return p;
            }
        }
        p++;
    }
    return NULL;
}

static bool append_entry(TarskiExplainSet *set, const TarskiExplainEntry *e) {
    if (set->count == set->cap) {
        uint32_t nc = (set->cap == 0u) ? 16u : set->cap * 2u;
        TarskiExplainEntry *p = (TarskiExplainEntry *)realloc(set->entries, (size_t)nc * sizeof(TarskiExplainEntry));
        if (!p) return false;
        set->entries = p;
        set->cap = nc;
    }
    set->entries[set->count++] = *e;
    return true;
}

static bool write_explain_json(const TarskiExplainSet *set, const char *out_path) {
    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    fputs("{\n", fp);
    fputs("  \"schema_version\": \"1.3.0\",\n", fp);
    fputs("  \"trust_tag\": ", fp);
    write_json_str(fp, TARSKI_EXPLAIN_TRUST_TAG);
    fputs(",\n  \"verified_by_kernel\": false,\n", fp);
    fputs("  \"excluded_from_ed25519_signature\": true,\n", fp);
    fputs("  \"generator\": ", fp);
    write_json_str(fp, set->generator[0] ? set->generator : "tarski-skeleton-v1.3");
    fputs(",\n  \"target_theorem\": ", fp);
    write_json_str(fp, set->target_theorem);
    if (set->executive_overview && set->executive_overview[0] != '\0') {
        fputs(",\n  \"executive_overview\": ", fp);
        write_json_str(fp, set->executive_overview);
    }
    if (set->semantic_audit && set->semantic_audit[0] != '\0') {
        fputs(",\n  \"semantic_audit\": ", fp);
        write_json_str(fp, set->semantic_audit);
    }
    fprintf(fp, ",\n  \"entry_count\": %u,\n", set->count);
    fputs("  \"explanations\": [\n", fp);

    for (uint32_t i = 0u; i < set->count; ++i) {
        const TarskiExplainEntry *e = &set->entries[i];
        fputs("    {\n", fp);
        fprintf(fp, "      \"step\": %u,\n", e->step);
        fputs("      \"name\": ", fp);
        write_json_str(fp, e->name);
        fputs(",\n      \"trust_tag\": ", fp);
        write_json_str(fp, TARSKI_EXPLAIN_TRUST_TAG);
        fputs(",\n      \"level_1_first_principles\": ", fp);
        write_json_str(fp, e->level_1_first_principles);
        fputs(",\n      \"level_2_conceptual\": ", fp);
        write_json_str(fp, e->level_2_conceptual);
        fputs(",\n      \"level_3_formal\": ", fp);
        write_json_str(fp, e->level_3_formal);
        fputs((i + 1u < set->count) ? "\n    },\n" : "\n    }\n", fp);
    }

    fputs("  ]\n}\n", fp);
    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}

static bool parse_explain_buffer(TarskiExplainSet *out, const char *buf, size_t len) {
    if (!out || !buf) return false;
    tarski_explain_init(out);

    char *gen = NULL;
    if (extract_str_in_range(buf, buf + len, "generator", &gen)) {
        snprintf(out->generator, sizeof(out->generator), "%s", gen);
        free(gen);
    }
    char *tgt = NULL;
    if (extract_str_in_range(buf, buf + len, "target_theorem", &tgt)) {
        snprintf(out->target_theorem, sizeof(out->target_theorem), "%s", tgt);
        free(tgt);
    }
    (void)extract_str_in_range(buf, buf + len, "executive_overview", &out->executive_overview);
    (void)extract_str_in_range(buf, buf + len, "semantic_audit", &out->semantic_audit);

    /* Always enforce canonical untrusted tag regardless of input contents. */
    snprintf(out->trust_tag, sizeof(out->trust_tag), "%s", TARSKI_EXPLAIN_TRUST_TAG);

    const char *arr = find_key_in_range(buf, buf + len, "explanations");
    if (!arr || *arr != '[') {
        tarski_explain_destroy(out);
        return false;
    }

    const char *p = arr + 1;
    bool ok = true;
    while (*p != '\0') {
        p = skip_ws(p);
        if (*p == ']') break;
        if (*p == ',') { p++; continue; }
        if (*p != '{') { ok = false; break; }
        const char *obj_end = find_matching_brace(p);
        if (!obj_end) { ok = false; break; }

        TarskiExplainEntry e;
        memset(&e, 0, sizeof(e));
        (void)extract_u32_in_range(p, obj_end, "step", &e.step);
        (void)extract_str_in_range(p, obj_end, "name", &e.name);
        (void)extract_str_in_range(p, obj_end, "level_1_first_principles", &e.level_1_first_principles);
        (void)extract_str_in_range(p, obj_end, "level_2_conceptual", &e.level_2_conceptual);
        (void)extract_str_in_range(p, obj_end, "level_3_formal", &e.level_3_formal);

        if (!e.name) e.name = dup_cstr("");
        if (!e.level_1_first_principles) e.level_1_first_principles = dup_cstr("");
        if (!e.level_2_conceptual) e.level_2_conceptual = dup_cstr("");
        if (!e.level_3_formal) e.level_3_formal = dup_cstr("");

        if (!e.name || !e.level_1_first_principles || !e.level_2_conceptual || !e.level_3_formal ||
            !append_entry(out, &e)) {
            free(e.name);
            free(e.level_1_first_principles);
            free(e.level_2_conceptual);
            free(e.level_3_formal);
            ok = false;
            break;
        }
        p = obj_end + 1;
    }

    if (!ok) tarski_explain_destroy(out);
    return ok;
}

static const char *normalize_provider(const char *provider) {
    if (!provider || provider[0] == '\0') return "gemini";
    if (strcmp(provider, "anthropic") == 0 || strcmp(provider, "claude") == 0) return "anthropic";
    if (strcmp(provider, "openai") == 0 || strcmp(provider, "astra") == 0) return "openai";
    return "gemini";
}

static const char *default_model_for_provider(const char *provider) {
    if (strcmp(provider, "anthropic") == 0) return "claude-sonnet-4-20250514";
    if (strcmp(provider, "openai") == 0) return "gpt-4o-mini";
    const char *env_m = getenv("TARSKI_GEMINI_MODEL");
    if (env_m && env_m[0] != '\0') return env_m;
    return TARSKI_DEFAULT_GEMINI_MODEL;
}

bool tarski_explain_build_endpoint_url(
    const char *provider,
    const char *model,
    const char *base_url,
    char *out_url,
    size_t cap
) {
    if (!out_url || cap == 0u) return false;
    const char *prov = normalize_provider(provider);
    const char *mod = (model && model[0] != '\0') ? model : default_model_for_provider(prov);

    char clean_base[384] = {0};
    if (base_url && base_url[0] != '\0') {
        size_t blen = strlen(base_url);
        while (blen > 0u && base_url[blen - 1u] == '/') blen--;
        if (blen >= sizeof(clean_base)) blen = sizeof(clean_base) - 1u;
        memcpy(clean_base, base_url, blen);
        clean_base[blen] = '\0';
    }

    int n = 0;
    if (strcmp(prov, "anthropic") == 0) {
        const char *b = clean_base[0] ? clean_base : "https://api.anthropic.com";
        n = snprintf(out_url, cap, "%s/v1/messages", b);
    } else if (strcmp(prov, "openai") == 0) {
        const char *b = clean_base[0] ? clean_base : "https://api.openai.com/v1";
        n = snprintf(out_url, cap, "%s/chat/completions", b);
    } else {
        const char *b = clean_base[0] ? clean_base : "https://generativelanguage.googleapis.com";
        n = snprintf(out_url, cap, "%s/v1beta/models/%s:generateContent", b, mod);
    }
    return n > 0 && (size_t)n < cap;
}

bool tarski_explain_parse_provider_response(
    const char *provider,
    const char *resp_json,
    size_t resp_len,
    const char *model_name,
    const char *fallback_target,
    TarskiExplainSet *out
) {
    if (!resp_json || resp_len == 0u || !out) return false;
    const char *prov = normalize_provider(provider);
    const char *mod = (model_name && model_name[0]) ? model_name : default_model_for_provider(prov);
    char *inner_text = NULL;

    if (strcmp(prov, "anthropic") == 0) {
        const char *content = find_key_in_range(resp_json, resp_json + resp_len, "content");
        if (!content || !extract_str_in_range(content, resp_json + resp_len, "text", &inner_text)) {
            return false;
        }
    } else if (strcmp(prov, "openai") == 0) {
        const char *choices = find_key_in_range(resp_json, resp_json + resp_len, "choices");
        if (!choices) return false;
        const char *msg = find_key_in_range(choices, resp_json + resp_len, "message");
        if (!msg || !extract_str_in_range(msg, resp_json + resp_len, "content", &inner_text)) {
            return false;
        }
    } else {
        const char *parts = find_key_in_range(resp_json, resp_json + resp_len, "parts");
        if (!parts || !extract_str_in_range(parts, resp_json + resp_len, "text", &inner_text)) {
            return false;
        }
    }

    if (!inner_text) return false;
    const char *json_start = strchr(inner_text, '{');
    if (!json_start) {
        free(inner_text);
        return false;
    }

    bool ok = parse_explain_buffer(out, json_start, strlen(json_start));
    free(inner_text);
    if (!ok) return false;

    snprintf(out->generator, sizeof(out->generator), "%s:%s", prov, mod);
    if (out->target_theorem[0] == '\0' && fallback_target && fallback_target[0]) {
        snprintf(out->target_theorem, sizeof(out->target_theorem), "%s", fallback_target);
    }
    snprintf(out->trust_tag, sizeof(out->trust_tag), "%s", TARSKI_EXPLAIN_TRUST_TAG);
    return true;
}

bool tarski_explain_parse_gemini_response(
    const char *resp_json,
    size_t resp_len,
    const char *model_name,
    const char *fallback_target,
    TarskiExplainSet *out
) {
    return tarski_explain_parse_provider_response("gemini", resp_json, resp_len, model_name, fallback_target, out);
}

static bool run_llm_explain(
    const char *ladder_json_path,
    const char *out_path,
    const char *provider,
    const char *api_key,
    const char *model_name,
    const char *base_url,
    bool semantic_audit
) {
    const char *prov = normalize_provider(provider);
    const char *mod = (model_name && model_name[0]) ? model_name : default_model_for_provider(prov);

    size_t ladder_len = 0u;
    char *ladder_buf = read_whole_file(ladder_json_path, &ladder_len);
    if (!ladder_buf) return false;

    char fallback_target[256] = {0};
    char *tgt = NULL;
    if (extract_str_in_range(ladder_buf, ladder_buf + ladder_len, "target_theorem", &tgt)) {
        snprintf(fallback_target, sizeof(fallback_target), "%s", tgt);
        free(tgt);
    }

    static const char *PROMPT_BASE =
        "You are a formal mathematics researcher explaining a verified Lean 4 proof ladder extracted by TARSKI. "
        "Given the JSON proof ladder below, return ONLY valid JSON matching this exact schema: "
        "{\"target_theorem\": string, \"executive_overview\": string, "
        "\"semantic_audit\": string, "
        "\"explanations\": [{\"step\": integer, \"name\": string, "
        "\"level_1_first_principles\": string, \"level_2_conceptual\": string, \"level_3_formal\": string}]}. "
        "Rules: "
        "(1) executive_overview: 3 concise paragraphs summarizing the overall proof strategy and referencing key verified step numbers. "
        "(2) level_1_first_principles: 2-3 sentences of plain-English mathematical intuition explaining WHY the step works (never mechanically read Lean syntax). "
        "(3) level_2_conceptual: 1-2 sentences explaining its structural role in the proof architecture. "
        "(4) level_3_formal: the exact Lean declaration kind, name, and formal signature from the ladder. ";
    static const char *PROMPT_SEMANTIC =
        "(5) semantic_audit: Critically inspect the target theorem signature and custom definitions for vacuous hypotheses, circular definitions, degenerate edge cases, or mismatch with declared intent; state clearly whether it appears sound or suspicious. ";
    static const char *PROMPT_NO_SEMANTIC =
        "(5) semantic_audit: set to empty string \"\". ";
    static const char *PROMPT_TAIL =
        "Do not invent theorems or claims not present in the ladder.\n\nPROOF LADDER JSON:\n";

    const char *sem_str = semantic_audit ? PROMPT_SEMANTIC : PROMPT_NO_SEMANTIC;
    size_t prompt_len = strlen(PROMPT_BASE) + strlen(sem_str) + strlen(PROMPT_TAIL) + ladder_len;
    char *full_prompt = (char *)malloc(prompt_len + 1u);
    if (!full_prompt) {
        free(ladder_buf);
        return false;
    }
    size_t off = 0u;
    memcpy(full_prompt + off, PROMPT_BASE, strlen(PROMPT_BASE)); off += strlen(PROMPT_BASE);
    memcpy(full_prompt + off, sem_str, strlen(sem_str)); off += strlen(sem_str);
    memcpy(full_prompt + off, PROMPT_TAIL, strlen(PROMPT_TAIL)); off += strlen(PROMPT_TAIL);
    memcpy(full_prompt + off, ladder_buf, ladder_len + 1u);
    free(ladder_buf);

    char req_path[256], resp_path[256];
    snprintf(req_path, sizeof(req_path), "/tmp/tarski_llm_req_%ld.json", (long)getpid());
    snprintf(resp_path, sizeof(resp_path), "/tmp/tarski_llm_resp_%ld.json", (long)getpid());

    FILE *rfp = fopen(req_path, "wb");
    if (!rfp) {
        free(full_prompt);
        return false;
    }
    if (strcmp(prov, "anthropic") == 0) {
        fputs("{\"model\":", rfp);
        write_json_str(rfp, mod);
        fputs(",\"max_tokens\":4096,\"temperature\":0.2,\"messages\":[{\"role\":\"user\",\"content\":", rfp);
        write_json_str(rfp, full_prompt);
        fputs("}]}\n", rfp);
    } else if (strcmp(prov, "openai") == 0) {
        fputs("{\"model\":", rfp);
        write_json_str(rfp, mod);
        fputs(",\"temperature\":0.2,\"response_format\":{\"type\":\"json_object\"},\"messages\":[{\"role\":\"user\",\"content\":", rfp);
        write_json_str(rfp, full_prompt);
        fputs("}]}\n", rfp);
    } else {
        fputs("{\"contents\":[{\"role\":\"user\",\"parts\":[{\"text\":", rfp);
        write_json_str(rfp, full_prompt);
        fputs("}]}],\"generationConfig\":{\"responseMimeType\":\"application/json\",\"temperature\":0.2}}\n", rfp);
    }
    bool req_ok = !ferror(rfp);
    if (fclose(rfp) != 0) req_ok = false;
    free(full_prompt);
    if (!req_ok) {
        (void)unlink(req_path);
        return false;
    }

    char url[512];
    if (!tarski_explain_build_endpoint_url(prov, mod, base_url, url, sizeof(url))) {
        (void)unlink(req_path);
        return false;
    }

    char auth_hdr[512];
    char data_arg[300];
    snprintf(data_arg, sizeof(data_arg), "@%s", req_path);

    const char *argv[24];
    size_t argc = 0u;
    argv[argc++] = "curl";
    argv[argc++] = "-sS";
    argv[argc++] = "--fail-with-body";
    argv[argc++] = "--max-time";
    argv[argc++] = "90";
    argv[argc++] = "-H";
    argv[argc++] = "Content-Type: application/json";

    if (strcmp(prov, "anthropic") == 0) {
        snprintf(auth_hdr, sizeof(auth_hdr), "x-api-key: %s", api_key);
        argv[argc++] = "-H";
        argv[argc++] = auth_hdr;
        argv[argc++] = "-H";
        argv[argc++] = "anthropic-version: 2023-06-01";
    } else if (strcmp(prov, "openai") == 0) {
        snprintf(auth_hdr, sizeof(auth_hdr), "Authorization: Bearer %s", api_key);
        argv[argc++] = "-H";
        argv[argc++] = auth_hdr;
    } else {
        snprintf(auth_hdr, sizeof(auth_hdr), "x-goog-api-key: %s", api_key);
        argv[argc++] = "-H";
        argv[argc++] = auth_hdr;
    }

    argv[argc++] = "-X";
    argv[argc++] = "POST";
    argv[argc++] = "--data-binary";
    argv[argc++] = data_arg;
    argv[argc++] = "-o";
    argv[argc++] = resp_path;
    argv[argc++] = url;
    argv[argc] = NULL;

    pid_t pid = fork();
    if (pid < 0) {
        (void)unlink(req_path);
        return false;
    }
    if (pid == 0) {
        char *const *mut_argv = (char *const *)(uintptr_t)argv;
        execvp("curl", mut_argv);
        _exit(127);
    }

    int wstatus = 0;
    while (waitpid(pid, &wstatus, 0) < 0) {
        if (errno != EINTR) break;
    }
    (void)unlink(req_path);

    if (!WIFEXITED(wstatus) || WEXITSTATUS(wstatus) != 0) {
        (void)unlink(resp_path);
        return false;
    }

    size_t resp_len = 0u;
    char *resp_buf = read_whole_file(resp_path, &resp_len);
    (void)unlink(resp_path);
    if (!resp_buf) return false;

    TarskiExplainSet parsed;
    bool ok = tarski_explain_parse_provider_response(prov, resp_buf, resp_len, mod, fallback_target, &parsed);
    free(resp_buf);
    if (!ok) return false;

    ok = write_explain_json(&parsed, out_path);
    tarski_explain_destroy(&parsed);
    return ok;
}

static bool run_external_explain_cmd(const char *ladder_json_path, const char *out_path, const char *cmd) {
    char full_cmd[2048];
    int n = snprintf(full_cmd, sizeof(full_cmd), "%s < '%s' > '%s'", cmd, ladder_json_path, out_path);
    if (n <= 0 || (size_t)n >= sizeof(full_cmd)) return false;
    int rc = system(full_cmd);
    if (rc != 0) return false;

    TarskiExplainSet parsed;
    tarski_explain_init(&parsed);
    if (!tarski_explain_load_file(&parsed, out_path)) {
        tarski_explain_destroy(&parsed);
        return false;
    }
    if (parsed.generator[0] == '\0') {
        snprintf(parsed.generator, sizeof(parsed.generator), "external-cmd");
    }
    bool ok = write_explain_json(&parsed, out_path);
    tarski_explain_destroy(&parsed);
    return ok;
}

static bool run_offline_skeleton(const char *ladder_json_path, const char *out_path) {
    size_t len = 0u;
    char *buf = read_whole_file(ladder_json_path, &len);
    if (!buf) return false;

    TarskiExplainSet set;
    tarski_explain_init(&set);
    snprintf(set.generator, sizeof(set.generator), "tarski-skeleton-v1.3");

    char *tgt = NULL;
    if (extract_str_in_range(buf, buf + len, "target_theorem", &tgt)) {
        snprintf(set.target_theorem, sizeof(set.target_theorem), "%s", tgt);
        free(tgt);
    }

    const char *steps_val = find_key_in_range(buf, buf + len, "steps");
    if (!steps_val || *steps_val != '[') {
        free(buf);
        tarski_explain_destroy(&set);
        return false;
    }

    const char *p = steps_val + 1;
    bool ok = true;
    while (*p != '\0') {
        p = skip_ws(p);
        if (*p == ']') break;
        if (*p == ',') { p++; continue; }
        if (*p != '{') { ok = false; break; }
        const char *obj_end = find_matching_brace(p);
        if (!obj_end) { ok = false; break; }

        uint32_t step_num = 0u, tier = 0u, dep_cnt = 0u;
        char *name = NULL, *kind = NULL, *tier_label = NULL, *sig = NULL;

        (void)extract_u32_in_range(p, obj_end, "step", &step_num);
        (void)extract_u32_in_range(p, obj_end, "tier", &tier);
        (void)extract_u32_in_range(p, obj_end, "dependent_count", &dep_cnt);
        (void)extract_str_in_range(p, obj_end, "name", &name);
        (void)extract_str_in_range(p, obj_end, "kind", &kind);
        (void)extract_str_in_range(p, obj_end, "tier_label", &tier_label);
        (void)extract_str_in_range(p, obj_end, "signature", &sig);

        char prereq_summary[512];
        prereq_summary[0] = '\0';
        uint32_t prereq_cnt = 0u;
        const char *pre_val = find_key_in_range(p, obj_end, "prerequisites");
        if (pre_val && pre_val < obj_end && *pre_val == '[') {
            const char *q = pre_val + 1;
            size_t poff = 0u;
            while (q < obj_end) {
                q = skip_ws(q);
                if (*q == ']') break;
                if (*q == ',') { q++; continue; }
                if (*q != '"') break;
                char *pnm = NULL;
                const char *next = parse_json_string(q, &pnm);
                if (!next) break;
                if (prereq_cnt < 4u && poff + 4u < sizeof(prereq_summary)) {
                    int wn = snprintf(prereq_summary + poff, sizeof(prereq_summary) - poff,
                                      "%s%s", (prereq_cnt > 0u) ? ", " : "", pnm);
                    if (wn > 0) poff += (size_t)wn;
                }
                prereq_cnt++;
                free(pnm);
                q = next;
            }
            if (prereq_cnt > 4u && poff + 16u < sizeof(prereq_summary)) {
                snprintf(prereq_summary + poff, sizeof(prereq_summary) - poff, " (+%u more)", prereq_cnt - 4u);
            }
        }

        const char *nm_s = name ? name : "(unnamed)";
        const char *kd_s = kind ? kind : "decl";
        const char *tl_s = tier_label ? tier_label : "Step";
        const char *sg_s = (sig && sig[0]) ? sig : "(signature unavailable)";

        char l1[1024], l2[1024], l3[1536];
        snprintf(l1, sizeof(l1),
                 "[Offline skeleton] %s (%s): %s. Prerequisites: %s. Used by %u downstream step(s).",
                 tl_s, kd_s, nm_s,
                 (prereq_cnt > 0u) ? prereq_summary : "none",
                 dep_cnt);
        snprintf(l2, sizeof(l2),
                 "Step %u | Tier %u (%s) | kind=%s | fan_in=%u | fan_out=%u",
                 step_num, tier, tl_s, kd_s, prereq_cnt, dep_cnt);
        snprintf(l3, sizeof(l3), "%s %s : %s", kd_s, nm_s, sg_s);

        TarskiExplainEntry entry;
        entry.step = step_num;
        entry.name = dup_cstr(nm_s);
        entry.level_1_first_principles = dup_cstr(l1);
        entry.level_2_conceptual = dup_cstr(l2);
        entry.level_3_formal = dup_cstr(l3);

        free(name); free(kind); free(tier_label); free(sig);

        if (!entry.name || !entry.level_1_first_principles ||
            !entry.level_2_conceptual || !entry.level_3_formal ||
            !append_entry(&set, &entry)) {
            free(entry.name);
            free(entry.level_1_first_principles);
            free(entry.level_2_conceptual);
            free(entry.level_3_formal);
            ok = false;
            break;
        }
        p = obj_end + 1;
    }

    free(buf);
    if (ok) ok = write_explain_json(&set, out_path);
    tarski_explain_destroy(&set);
    return ok;
}

static const char *resolve_api_key(const char *prov, const TarskiExplainConfig *cfg) {
    if (cfg && cfg->api_key && cfg->api_key[0] != '\0') return cfg->api_key;
    if (strcmp(prov, "anthropic") == 0) return getenv("ANTHROPIC_API_KEY");
    if (strcmp(prov, "openai") == 0) return getenv("OPENAI_API_KEY");
    if (cfg && cfg->gemini_api_key && cfg->gemini_api_key[0] != '\0') return cfg->gemini_api_key;
    return getenv("GEMINI_API_KEY");
}

bool tarski_explain_generate_ex(
    const char *ladder_json_path,
    const char *out_path,
    const TarskiExplainConfig *cfg
) {
    if (!ladder_json_path || !out_path) return false;
    if (cfg && cfg->skeleton_only) {
        return run_offline_skeleton(ladder_json_path, out_path);
    }
    if (cfg && cfg->external_cmd && cfg->external_cmd[0] != '\0') {
        return run_external_explain_cmd(ladder_json_path, out_path, cfg->external_cmd);
    }

    const char *prov = normalize_provider(cfg ? cfg->provider : NULL);
    const char *api_key = resolve_api_key(prov, cfg);
    const char *base_url = (cfg && cfg->base_url && cfg->base_url[0]) ? cfg->base_url : getenv("TARSKI_LLM_BASE_URL");
    const char *model = (cfg && cfg->model && cfg->model[0]) ? cfg->model : default_model_for_provider(prov);
    bool sem = cfg ? cfg->semantic_audit : false;

    if (api_key && api_key[0] != '\0') {
        return run_llm_explain(ladder_json_path, out_path, prov, api_key, model, base_url, sem);
    }
    return run_offline_skeleton(ladder_json_path, out_path);
}

bool tarski_explain_generate_file(
    const char *ladder_json_path,
    const char *out_path,
    const char *external_cmd
) {
    TarskiExplainConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.external_cmd = external_cmd;
    cfg.skeleton_only = (external_cmd == NULL || external_cmd[0] == '\0');
    return tarski_explain_generate_ex(ladder_json_path, out_path, &cfg);
}

bool tarski_explain_load_file(TarskiExplainSet *out, const char *explain_json_path) {
    if (!out || !explain_json_path) return false;
    size_t len = 0u;
    char *buf = read_whole_file(explain_json_path, &len);
    if (!buf) return false;
    bool ok = parse_explain_buffer(out, buf, len);
    free(buf);
    return ok;
}