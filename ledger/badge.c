#define _POSIX_C_SOURCE 200809L

#include "ledger/badge.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static bool ensure_parent_dirs(const char *path) {
    char tmp[1024];
    size_t len = strlen(path);
    if (len == 0u || len >= sizeof(tmp)) return false;
    memcpy(tmp, path, len + 1u);

    for (char *p = tmp + 1; *p != '\0'; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) {
                return false;
            }
            *p = '/';
        }
    }
    return true;
}

bool tarski_badge_write_svg(const TarskiReceiptInput *in, const char *out_path) {
    if (!in || !out_path) return false;

    TarskiVerdict verdict = tarski_compute_verdict(in->gauntlet, in->audit, in->spec);
    const char *bg_right = "#C80815";
    char right_label[96];

    uint32_t passed = in->gauntlet ? in->gauntlet->kernels_passed : 0u;
    uint32_t active = in->gauntlet ? (in->gauntlet->kernels_passed + in->gauntlet->kernels_failed) : 0u;

    switch (verdict) {
        case TARSKI_VERDICT_VERIFIED:
            bg_right = "#15803D";
            snprintf(right_label, sizeof(right_label), "VERIFIED \xC2\xB7 %u/%u KERNELS", passed, active);
            break;
        case TARSKI_VERDICT_AUDIT_ONLY:
            bg_right = "#B45309";
            snprintf(right_label, sizeof(right_label), "AUDIT ONLY");
            break;
        case TARSKI_VERDICT_REJECTED_AXIOM:
            bg_right = "#C80815";
            snprintf(right_label, sizeof(right_label), "REJECTED \xC2\xB7 AXIOM");
            break;
        case TARSKI_VERDICT_TIMEOUT:
        case TARSKI_VERDICT_REJECTED_SPEC:
            bg_right = "#C80815";
            snprintf(right_label, sizeof(right_label), "REJECTED \xC2\xB7 SPEC");
            break;
        case TARSKI_VERDICT_REJECTED_KERNEL:
            bg_right = "#C80815";
            snprintf(right_label, sizeof(right_label), "REJECTED \xC2\xB7 KERNEL");
            break;
        default:
            bg_right = "#C80815";
            snprintf(right_label, sizeof(right_label), "REJECTED");
            break;
    }

    size_t rlen = strlen(right_label);
    unsigned int left_w = 82u;
    unsigned int right_w = (unsigned int)(rlen * 7u + 24u);
    if (right_w < 92u) right_w = 92u;
    unsigned int total_w = left_w + right_w;
    unsigned int right_cx = left_w + right_w / 2u;

    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    fprintf(fp,
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%u\" height=\"24\" role=\"img\" aria-label=\"TARSKI: %s\">\n"
        "  <title>TARSKI: %s</title>\n"
        "  <clipPath id=\"r\"><rect width=\"%u\" height=\"24\" rx=\"3\" fill=\"#fff\"/></clipPath>\n"
        "  <g clip-path=\"url(#r)\">\n"
        "    <rect width=\"%u\" height=\"24\" fill=\"#1C1917\"/>\n"
        "    <rect x=\"%u\" width=\"%u\" height=\"24\" fill=\"%s\"/>\n"
        "  </g>\n"
        "  <g font-family=\"ui-monospace,SFMono-Regular,Menlo,Monaco,Consolas,monospace\" font-size=\"10.5\" font-weight=\"700\" letter-spacing=\"0.8\">\n"
        "    <path d=\"M11 17 L15 7 L19 17 L17.1 17 L15 11.4 L12.9 17 Z\" fill=\"#C80815\"/>\n"
        "    <text x=\"24\" y=\"15.5\" fill=\"#F8F6F1\">TARSKI</text>\n"
        "    <text x=\"%u\" y=\"15.5\" fill=\"#FFFFFF\" text-anchor=\"middle\">%s</text>\n"
        "  </g>\n"
        "</svg>\n",
        total_w, right_label, right_label,
        total_w,
        left_w,
        left_w, right_w, bg_right,
        right_cx, right_label);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}

bool tarski_ci_write_workflow(const char *target_theorem, const char *out_path) {
    if (!out_path || out_path[0] == '\0') return false;
    const char *tgt = (target_theorem && target_theorem[0] != '\0')
        ? target_theorem
        : "Main.target_theorem";

    if (!ensure_parent_dirs(out_path)) return false;

    FILE *fp = fopen(out_path, "wb");
    if (!fp) return false;

    fprintf(fp,
        "name: TARSKI Formal Verification Audit\n"
        "\n"
        "on:\n"
        "  push:\n"
        "    branches: [ main ]\n"
        "  pull_request:\n"
        "\n"
        "jobs:\n"
        "  tarski-audit:\n"
        "    runs-on: ubuntu-latest\n"
        "    steps:\n"
        "      - name: Checkout repository\n"
        "        uses: actions/checkout@v4\n"
        "\n"
        "      - name: Install Elan / Lean 4 toolchain\n"
        "        run: |\n"
        "          curl https://raw.githubusercontent.com/leanprover/elan/master/elan-init.sh -sSf | sh -s -- -y --default-toolchain none\n"
        "          echo \"$HOME/.elan/bin\" >> \"$GITHUB_PATH\"\n"
        "\n"
        "      - name: Build Lean 4 project\n"
        "        run: lake build\n"
        "\n"
        "      - name: Run TARSKI Multi-Kernel Audit\n"
        "        run: |\n"
        "          tarski keygen --dir .tarski_ci_keys\n"
        "          tarski audit . \\\n"
        "            --target %s \\\n"
        "            --fast \\\n"
        "            --jobs 4 \\\n"
        "            --key .tarski_ci_keys \\\n"
        "            --receipt tarski.receipt.json \\\n"
        "            --ladder tarski.ladder.json \\\n"
        "            --html tarski_report.html \\\n"
        "            --badge tarski_badge.svg\n"
        "          tarski verify tarski.receipt.json\n"
        "\n"
        "      - name: Upload Verification Artifacts\n"
        "        if: always()\n"
        "        uses: actions/upload-artifact@v4\n"
        "        with:\n"
        "          name: tarski-verification-artifacts\n"
        "          path: |\n"
        "            tarski.receipt.json\n"
        "            tarski.ladder.json\n"
        "            tarski_report.html\n"
        "            tarski_badge.svg\n",
        tgt);

    bool ok = !ferror(fp);
    if (fclose(fp) != 0) ok = false;
    return ok;
}