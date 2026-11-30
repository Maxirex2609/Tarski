#ifndef TARSKI_DECOMPILER_ATTRIBUTION_H
#define TARSKI_DECOMPILER_ATTRIBUTION_H

#include "decompiler/dag.h"

#include <stdbool.h>
#include <stdint.h>

#define TARSKI_ATTR_TOP_K 16u

typedef enum TarskiAttrCategory {
    TARSKI_ATTR_LOCAL = 0,
    TARSKI_ATTR_MATHLIB,
    TARSKI_ATTR_STD,
    TARSKI_ATTR_INIT,
    TARSKI_ATTR_BATTERIES,
    TARSKI_ATTR_LEAN,
    TARSKI_ATTR_EXTERNAL
} TarskiAttrCategory;

typedef struct TarskiAttrGroup {
    char namespace_area[128];
    TarskiAttrCategory category;
    uint32_t direct_count;
    uint32_t transitive_count;
    uint32_t theorem_count;
    uint32_t def_count;
    uint32_t axiom_count;
} TarskiAttrGroup;

typedef struct TarskiAttrLoadBearing {
    uint32_t node_id;
    char name[256];
    char area[128];
    TarskiAttrCategory category;
    TarskiDeclKind kind;
    uint32_t cone_in_degree;
    bool is_direct;
} TarskiAttrLoadBearing;

typedef struct TarskiAttribution {
    bool computed;
    char target_root_ns[128];
    uint32_t total_dependencies;
    uint32_t direct_dependencies;

    uint32_t local_count;
    uint32_t mathlib_count;
    uint32_t std_count;
    uint32_t init_count;
    uint32_t batteries_count;
    uint32_t lean_count;
    uint32_t external_count;

    TarskiAttrGroup *groups;
    uint32_t group_count;

    TarskiAttrLoadBearing top_upstream[TARSKI_ATTR_TOP_K];
    uint32_t top_upstream_count;
} TarskiAttribution;

const char *tarski_attr_category_str(TarskiAttrCategory cat);

bool tarski_attribution_build(
    const TarskiDag *dag,
    const TarskiAuditResult *audit,
    TarskiAttribution *out
);

void tarski_attribution_destroy(TarskiAttribution *attr);

#endif /* TARSKI_DECOMPILER_ATTRIBUTION_H */