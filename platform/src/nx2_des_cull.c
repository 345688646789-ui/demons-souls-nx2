/* v21: frustum-only cull of opaque meshes, after liartes nx_des_cull.c.
 * The liartes header nx_des_cull.h is not in the copied tree, so the box and
 * clip tests are rewritten here. Depth occlusion is not used.
 * A mesh is skipped only when all 8 world-box corners are outside one side
 * plane and every corner has w > 0. Anything uncertain is drawn. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

extern uint8_t* vm_base;

unsigned long long nx2_cull_asked, nx2_cull_skipped;

typedef struct { float lo[3], hi[3]; } CullBox;
typedef struct { float m[4][4]; } CullMat;

static uint32_t be32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

static float bef(uint32_t ea)
{
    uint32_t v = be32(ea);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

static int heap(uint32_t ea) { return ea >= 0x10000u && ea < 0xE0000000u; }

static int box_ok(const CullBox* b)
{
    for (int k = 0; k < 3; k++)
        if (!isfinite(b->lo[k]) || !isfinite(b->hi[k]) || b->lo[k] > b->hi[k]) return 0;
    return 1;
}

#define MESHES 4096
typedef struct { uint32_t mesh, data, stride, count, sum[4]; CullBox box; int ok; } MeshBox;

static const MeshBox* mesh_box(uint32_t context, uint32_t mesh)
{
    static MeshBox* table;
    static unsigned used;
    if (!table && !(table = (MeshBox*)calloc(MESHES, sizeof *table))) return NULL;
    const uint32_t h = be32(mesh), count = be32(mesh + 0x1C), first = be32(mesh + 0x14) + be32(mesh + 0x18);
    if (!(h >> 31) || !count || count > 0x10000u || first > 0x100000u) return NULL;
    const uint32_t mgr = be32(context + 4), list = heap(mgr) ? be32(mgr + 0x18) : 0, sets = heap(list) ? be32(list + 4) : 0;
    const uint32_t set = heap(sets) ? be32(sets + ((h << 7) & 0x7FFFFF80u)) : 0, buffer = heap(set) ? be32(set + 0x10) : 0;
    const uint32_t stride = buffer ? be32(set + 0x14) : 0, base = heap(buffer) ? be32(buffer + 0x1C) : 0;
    if (stride < 12 || stride > 256 || base < 0xC0000000u || base >= 0xCFF00000u) return NULL;
    const uint32_t data = base + first * stride;
    if (data + count * stride > 0xD0000000u || data < base) return NULL;
    const uint32_t mid = data + count / 2 * stride, last = data + (count - 1) * stride;
    const uint32_t sum[4] = { be32(data), be32(data + 8), be32(mid), be32(last + 4) };
    unsigned i = (mesh >> 2) * 2654435761u >> 20;
    while (table[i].mesh && table[i].mesh != mesh) i = (i + 1) % MESHES;
    MeshBox* e = &table[i];
    if (e->mesh == mesh && e->data == data && e->stride == stride && e->count == count && !memcmp(e->sum, sum, sizeof sum))
        return e;
    if (!e->mesh && ++used > MESHES * 3 / 4) {
        memset(table, 0, MESHES * sizeof *table);
        used = 1;
        e = &table[(mesh >> 2) * 2654435761u >> 20];
    }
    e->mesh = mesh; e->data = data; e->stride = stride; e->count = count;
    memcpy(e->sum, sum, sizeof sum);
    e->box.lo[0] = e->box.lo[1] = e->box.lo[2] = 1e30f;
    e->box.hi[0] = e->box.hi[1] = e->box.hi[2] = -1e30f;
    e->ok = 1;
    for (uint32_t v = 0; v < count; v++)
        for (int k = 0; k < 3; k++) {
            const float f = bef(data + v * stride + 4u * (uint32_t)k);
            if (!isfinite(f)) e->ok = 0;
            if (f < e->box.lo[k]) e->box.lo[k] = f;
            if (f > e->box.hi[k]) e->box.hi[k] = f;
        }
    e->ok = e->ok && box_ok(&e->box);
    return e;
}

static int box_world(const CullBox* box, uint32_t mesh, uint32_t remap, uint32_t mats, uint32_t nmats, CullBox* out)
{
    int n = 0;
    out->lo[0] = out->lo[1] = out->lo[2] = 1e30f;
    out->hi[0] = out->hi[1] = out->hi[2] = -1e30f;
    for (; n < 28; n++) {
        int bone = (int16_t)(be32((mesh + 0x34 + 2u * (uint32_t)n) & ~3u) >> (n & 1 ? 0 : 16));
        if (bone < 0) break;
        if (remap) {
            if (bone >= (int)be32(remap + 4)) break;
            const uint32_t at = be32(remap + 8) + 2u * (uint32_t)bone;
            bone = (int16_t)(be32(at & ~3u) >> (at & 2 ? 0 : 16));
            if (bone < 0) break;
        }
        if ((uint32_t)bone >= nmats) return 0;
        const uint32_t row = mats + 48u * (uint32_t)bone;
        for (uint32_t i = 0; i < 3; i++) {
            float l = bef(row + 16 * i + 12), u = l;
            for (uint32_t k = 0; k < 3; k++) {
                const float m = bef(row + 16 * i + 4 * k), x = m * box->lo[k], y = m * box->hi[k];
                l += x < y ? x : y;
                u += x < y ? y : x;
            }
            if (l < out->lo[i]) out->lo[i] = l;
            if (u > out->hi[i]) out->hi[i] = u;
        }
    }
    return n && box_ok(out);
}

static CullMat mat_at(uint32_t ea)
{
    CullMat m;
    for (int i = 0; i < 16; i++)
        m.m[i / 4][i % 4] = bef(ea + 4u * (uint32_t)i);
    return m;
}

/* Same multiply as a row-stored transform: out row r is row r of a applied through b.
 * liartes multiplies camera+0x50 by camera+0x90. */
static CullMat mul(const CullMat* a, const CullMat* b)
{
    CullMat o;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a->m[r][k] * b->m[k][c];
            o.m[r][c] = s;
        }
    return o;
}

/* 1 only if the whole box is outside one side of the view. */
static int beyond(const CullMat* vp, const CullBox* b)
{
    float cx[8], cy[8], cz[8], cw[8];
    int n = 0;
    for (int ix = 0; ix < 2; ix++)
        for (int iy = 0; iy < 2; iy++)
            for (int iz = 0; iz < 2; iz++) {
                const float p[4] = { ix ? b->hi[0] : b->lo[0], iy ? b->hi[1] : b->lo[1], iz ? b->hi[2] : b->lo[2], 1.0f };
                float o[4];
                for (int c = 0; c < 4; c++)
                    o[c] = p[0] * vp->m[0][c] + p[1] * vp->m[1][c] + p[2] * vp->m[2][c] + p[3] * vp->m[3][c];
                if (!isfinite(o[0]) || !isfinite(o[1]) || !isfinite(o[2]) || !isfinite(o[3]) || o[3] <= 1e-4f)
                    return 0;
                cx[n] = o[0]; cy[n] = o[1]; cz[n] = o[2]; cw[n] = o[3];
                n++;
            }
    int left = 1, right = 1, bottom = 1, top = 1, nearp = 1, farp = 1;
    for (int i = 0; i < 8; i++) {
        if (!(cx[i] < -cw[i])) left = 0;
        if (!(cx[i] > cw[i])) right = 0;
        if (!(cy[i] < -cw[i])) bottom = 0;
        if (!(cy[i] > cw[i])) top = 0;
        if (!(cz[i] < 0.0f)) nearp = 0;
        if (!(cz[i] > cw[i])) farp = 0;
    }
    return left || right || bottom || top || nearp || farp;
}

int desnx_cull(uint32_t entity, uint32_t context, uint32_t subset)
{
    (void)entity; (void)context; (void)subset;
    return 0;
}

/* v27: the same frustum test, for the native mesh loop (nat/ppu_native_draw.inc). */
int desnx_cull_mesh_of(uint32_t params, uint32_t bones, uint32_t context, uint32_t mesh)
{
    static int off = -1;
    if (off < 0) { const char* e = getenv("DES_CULL_OCC"); off = e && e[0] == '0'; }
    if (off || !vm_base || !heap(context) || !heap(mesh)) return 0;
    nx2_cull_asked++;
    const uint32_t flags = be32(context + 0x10);
    if (flags != 0x00000100u && flags != 0x00010000u) return 0;
    const uint32_t camera = be32(context + 0x84);
    if (!heap(camera)) return 0;
    if (!heap(params) || be32(params + 0x88)) return 0;
    if (!heap(bones)) return 0;
    const uint32_t mats = be32(bones + 0xC);
    const MeshBox* e = mesh_box(context, mesh);
    CullBox b;
    if (!e || !e->ok || !heap(mats) || !box_world(&e->box, mesh, be32(params + 4), mats, be32(bones + 8), &b))
        return 0;
    for (int k = 0; k < 3; k++) { b.lo[k] -= 0.1f; b.hi[k] += 0.1f; }
    /* v27: the camera's view-projection, kept while its two matrices stay the same. */
    static uint8_t kept_raw[128];
    static CullMat kept_vp;
    static int kept;
    if (!kept || memcmp(kept_raw, vm_base + camera + 0x50, 128)) {
        memcpy(kept_raw, vm_base + camera + 0x50, 128);
        const CullMat m50 = mat_at(camera + 0x50), m90 = mat_at(camera + 0x90);
        kept_vp = mul(&m50, &m90);
        kept = 1;
    }
    if (!beyond(&kept_vp, &b)) return 0;
    nx2_cull_skipped++;
    return 1;
}

void desnx_cull_ahead(uint32_t params, uint32_t bones, uint32_t mesh)
{
    if (!vm_base || !heap(bones) || !heap(params) || !heap(mesh)) return;
    const uint32_t mats = be32(bones + 0xC), nmats = be32(bones + 8), remap = be32(params + 4);
    if (!heap(mats)) return;
    int bone = (int16_t)(be32((mesh + 0x34) & ~3u) >> 16);
    if (bone >= 0 && remap) {
        if (!heap(remap) || bone >= (int)be32(remap + 4)) return;
        const uint32_t at = be32(remap + 8) + 2u * (uint32_t)bone;
        if (!heap(at)) return;
        bone = (int16_t)(be32(at & ~3u) >> (at & 2 ? 0 : 16));
    }
    if (bone < 0 || (uint32_t)bone >= nmats) return;
    __builtin_prefetch(vm_base + mats + 48u * (uint32_t)bone, 0, 3);
}

int desnx_cull_mesh(uint32_t sp, uint32_t context, uint32_t mesh)
{
    if (!vm_base || !heap(context) || !heap(mesh) || !heap(sp)) return 0;
    return desnx_cull_mesh_of(be32(sp + 0xB4), be32(sp + (be32(mesh + 8) >> 24 ? 0xBC : 0xB8)), context, mesh);
}
