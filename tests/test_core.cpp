// Qt 非依存コア(2D/3D)の検証。各モデルの成長・対称性・grow()・メッシュ削減を確認。
#include "GravnerGriffeath3DModel.h"
#include "GravnerGriffeathModel.h"
#include "Reiter3DModel.h"
#include "ReiterModel.h"

#include <cmath>
#include <cstdio>

static int report2D(CrystalModel &m, const char *label) {
    int failures = 0;
    std::printf("=== %s ===\n", label);
    auto stats = [&](long long step, long long &outFrozen, int &outMaxR) {
        const int D = m.diameter();
        const int c = m.center();
        long long frozen = 0;
        int maxR = 0;
        for (int ri = 0; ri < D; ++ri)
            for (int qi = 0; qi < D; ++qi)
                if (m.frozen(qi, ri)) {
                    ++frozen;
                    const int dq = qi - c, dr = ri - c;
                    const int hd =
                        (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
                    if (hd > maxR) maxR = hd;
                }
        outFrozen = frozen;
        outMaxR = maxR;
        std::printf("  step %4lld : frozen=%-6lld maxRadius=%d\n", step, frozen,
                    maxR);
    };
    long long frozen = 0;
    int maxR = 0;
    stats(0, frozen, maxR);
    for (int run = 1; run <= 5; ++run) {
        for (int i = 0; i < 100; ++i) m.step();
        stats(m.stepCount(), frozen, maxR);
    }
    if (frozen <= 1 || maxR <= 0) {
        std::fprintf(stderr, "FAIL: %s did not grow (frozen=%lld, maxR=%d)\n",
                     label, frozen, maxR);
        ++failures;
    }

    // D6 対称チェック(60°回転 + 鏡映)
    const int c = m.center();
    const int checkR = std::min(100, m.radius());
    long long mismRot = 0, mismRef = 0, checked = 0;
    for (int dq = -checkR; dq <= checkR; ++dq)
        for (int dr = -checkR; dr <= checkR; ++dr) {
            const int hd = (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
            if (hd > checkR) continue;
            const bool a = m.frozen(c + dq, c + dr);
            const bool rot = m.frozen(c - dr, c + dq + dr); // 60°回転
            const bool ref = m.frozen(c + dr, c + dq);      // 鏡映
            ++checked;
            if (a != rot) ++mismRot;
            if (a != ref) ++mismRef;
        }
    std::printf("  D6 symmetry: rot=%lld/%lld ref=%lld/%lld mismatches\n\n",
                mismRot, checked, mismRef, checked);
    if (mismRot != 0 || mismRef != 0) {
        std::fprintf(stderr, "FAIL: %s broke D6 symmetry\n", label);
        ++failures;
    }
    return failures;
}

static int report3D(Crystal3DModel &m, const char *label, int steps) {
    int failures = 0;
    std::printf("=== %s ===\n", label);
    for (int i = 0; i < steps; ++i) m.step();
    const int D = m.diameter();
    const int c = m.center();
    const int Hz = m.layers();
    long long frozen = 0;
    for (int z = 0; z < Hz; ++z)
        for (int ri = 0; ri < D; ++ri)
            for (int qi = 0; qi < D; ++qi)
                if (m.frozen(qi, ri, z)) ++frozen;
    const int maxR = m.grownRadius();
    std::printf("  step %4lld : frozen=%-6lld maxRadius=%d\n",
                m.stepCount(), frozen, maxR);
    if (frozen <= 1 || maxR <= 0) {
        std::fprintf(stderr, "FAIL: %s did not grow\n", label);
        ++failures;
    }

    // D6h 対称チェック(面内60°回転 + 垂直ミラー)
    long long mismRot = 0, mismZ = 0, checked = 0;
    const int R = m.radius();
    for (int z = 0; z < Hz; ++z) {
        const int mz = Hz - 1 - z;
        for (int dq = -R; dq <= R; ++dq)
            for (int dr = -R; dr <= R; ++dr) {
                const int hd = (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
                if (hd > R) continue;
                const bool a = m.frozen(c + dq, c + dr, z);
                const bool rot = m.frozen(c - dr, c + dq + dr, z);
                const bool mir = m.frozen(c + dq, c + dr, mz);
                ++checked;
                if (a != rot) ++mismRot;
                if (a != mir) ++mismZ;
            }
    }
    std::printf("  D6h symmetry: rot=%lld/%lld z-mirror=%lld/%lld mismatches\n\n",
                mismRot, checked, mismZ, checked);
    if (mismRot != 0 || mismZ != 0) {
        std::fprintf(stderr, "FAIL: %s broke D6h symmetry\n", label);
        ++failures;
    }
    return failures;
}

int main() {
    int failures = 0;

    ReiterModel r(120);
    r.applyPreset(0);
    r.reset();
    failures += report2D(r, "Reiter (Dendrite)");

    GravnerGriffeathModel g(120);
    g.applyPreset(2); // Stellar dendrite
    g.reset();
    failures += report2D(g, "Gravner-Griffeath (Stellar dendrite)");

    // grow() 拡張テスト(拡張後に凍結セル数が保持され継続成長すること)
    {
        ReiterModel rg(20);
        rg.applyPreset(0);
        for (int i = 0; i < 40; ++i) rg.step();
        const int beforeR = rg.grownRadius();
        rg.grow(35);
        if (rg.radius() != 35 || rg.grownRadius() != beforeR) {
            std::fprintf(stderr, "FAIL: ReiterModel::grow() lost state\n");
            ++failures;
        }
        for (int i = 0; i < 20; ++i) rg.step();
        if (rg.grownRadius() < beforeR) {
            std::fprintf(stderr, "FAIL: ReiterModel did not keep growing after grow()\n");
            ++failures;
        }
    }

    // 3D モデル検証
    {
        Reiter3DModel r3(16, 15);
        r3.applyPreset(1);
        r3.reset();
        failures += report3D(r3, "Reiter 3D (Plate)", 60);

        GravnerGriffeath3DModel g3(18, 11);
        g3.applyPreset(0);
        g3.reset();
        failures += report3D(g3, "Gravner-Griffeath 3D (Stellar dendrite)", 60);
    }

    // 側面カリングの削減効果(辺i→隣接の対応は MeshBuilder と同じ)
    static const int edgeNq[6] = {+1, 0, -1, -1, 0, +1};
    static const int edgeNr[6] = {0, +1, +1, 0, -1, -1};
    const int D = g.diameter();
    long long frozen = 0, triNaive = 0, triCulled = 0;
    long long vSoup = 0, vIndexed = 0;
    for (int ri = 1; ri < D - 1; ++ri)
        for (int qi = 1; qi < D - 1; ++qi) {
            if (!g.frozen(qi, ri)) continue;
            ++frozen;
            triNaive += 24; // 上6+下6+側12
            int sides = 0;
            for (int e = 0; e < 6; ++e)
                if (!g.frozen(qi + edgeNq[e], ri + edgeNr[e])) ++sides;
            const long long tri = 12 + 2 * sides; // カリング後の三角形
            triCulled += tri;
            vSoup += 3 * tri;            // 三角形スープ(頂点複製)
            vIndexed += 14 + 4 * sides;  // インデックス化(上7+下7+側4)
        }
    std::printf("=== Mesh reduction (GG @500) ===\n");
    std::printf("  frozen cells     : %lld\n", frozen);
    if (triNaive > 0 && vSoup > 0) {
        std::printf("  triangles naive  : %lld\n", triNaive);
        std::printf("  triangles culled : %lld  (%.1f%% reduction)\n", triCulled,
                    100.0 * (triNaive - triCulled) / triNaive);
        std::printf("  vertices soup    : %lld\n", vSoup);
        std::printf("  vertices indexed : %lld  (%.1f%% reduction)\n", vIndexed,
                    100.0 * (vSoup - vIndexed) / vSoup);
    } else {
        std::fprintf(stderr, "FAIL: no frozen cells for mesh reduction check\n");
        ++failures;
    }

    return failures == 0 ? 0 : 1;
}
