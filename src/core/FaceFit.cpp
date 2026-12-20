// SculptForge - open source digital sculpting
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/FaceFit.h"

#include "core/Json.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <sstream>

namespace sf {

namespace assets {
extern const unsigned char faceLandmarkTableData[];
extern const unsigned long long faceLandmarkTableData_size;
} // namespace assets

namespace {

using V3 = std::array<double, 3>;
using M3 = std::array<double, 9>; // row-major

V3 add(V3 a, V3 b) { return {a[0] + b[0], a[1] + b[1], a[2] + b[2]}; }
V3 sub(V3 a, V3 b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
V3 mul(double s, V3 a) { return {s * a[0], s * a[1], s * a[2]}; }
double dot(V3 a, V3 b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 cross(V3 a, V3 b) { return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]}; }
double norm(V3 a) { return std::sqrt(dot(a, a)); }
V3 mv(const M3& m, V3 v) {
    return {m[0] * v[0] + m[1] * v[1] + m[2] * v[2], m[3] * v[0] + m[4] * v[1] + m[5] * v[2],
            m[6] * v[0] + m[7] * v[1] + m[8] * v[2]};
}
M3 mm(const M3& a, const M3& b) {
    M3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            for (int k = 0; k < 3; ++k) r[i * 3 + j] += a[i * 3 + k] * b[k * 3 + j];
    return r;
}
M3 rodrigues(V3 w) {
    const double th = norm(w);
    const M3 I{1, 0, 0, 0, 1, 0, 0, 0, 1};
    if (th < 1e-12) return I;
    const V3 k = mul(1.0 / th, w);
    const M3 K{0, -k[2], k[1], k[2], 0, -k[0], -k[1], k[0], 0};
    const M3 K2 = mm(K, K);
    M3 R{};
    for (int i = 0; i < 9; ++i) R[i] = I[i] + std::sin(th) * K[i] + (1 - std::cos(th)) * K2[i];
    return R;
}
M3 rotY(double a) { return {std::cos(a), 0, std::sin(a), 0, 1, 0, -std::sin(a), 0, std::cos(a)}; }
const M3 kModelToCamera{1, 0, 0, 0, -1, 0, 0, 0, -1};

struct Pose {
    M3 R;
    V3 t;
};
Pose toPose(const FacePose& p) {
    Pose r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.R[i * 3 + j] = p.rotation[j][i]; // glm is column-major
    r.t = {p.translation.x, p.translation.y, p.translation.z};
    return r;
}
FacePose fromPose(const Pose& p) {
    FacePose r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.rotation[j][i] = float(p.R[i * 3 + j]);
    r.translation = glm::vec3(float(p.t[0]), float(p.t[1]), float(p.t[2]));
    return r;
}

struct Cam {
    double f, cx, cy;
};

// The landmarks' positions at zero and their component rows (calibration applied), for the fitted components only.
struct LmData {
    int nId = 0, nEx = 0, n = 0;
    std::vector<V3> base;      // n
    std::vector<double> basis; // n * (nId + nEx) * 3
};
LmData lmData(const GnmHeadModel& model, const FaceLandmarkTable& table, int nId, int nEx, FaceLandmarkModel which) {
    LmData d;
    d.nId = nId, d.nEx = nEx, d.n = int(table.points.size());
    const int C = nId + nEx;
    const size_t V = model.vertexCount();
    d.base.resize(d.n);
    d.basis.assign(size_t(d.n) * C * 3, 0.0);
    for (int l = 0; l < d.n; ++l) {
        const auto& pt = table.points[l];
        const glm::vec3 t = model.templatePositions[pt.vertex] + pt.offset[int(which)];
        d.base[l] = {t.x, t.y, t.z};
        for (int k = 0; k < C; ++k) {
            const GnmHeadComponent& c = k < nId ? model.identity[k] : model.expression[k - nId];
            for (int a = 0; a < 3; ++a) d.basis[(size_t(l) * C + k) * 3 + a] = c.scale * c.data[a * V + pt.vertex];
        }
    }
    return d;
}

struct State {
    std::vector<double> id, ex;
    std::vector<Pose> poses;
    double f = 1.0; // focal multiplier
    double cost = 0;
};

struct Obs {
    Cam cam;
    std::vector<std::array<double, 2>> p;
    std::vector<double> sigma; // 0 = not seen
};

std::vector<V3> lmPositions(const LmData& d, const State& s) {
    const int C = d.nId + d.nEx;
    std::vector<V3> pos(d.base);
    for (int l = 0; l < d.n; ++l) {
        const double* b = &d.basis[size_t(l) * C * 3];
        for (int k = 0; k < d.nId; ++k)
            if (s.id[k] != 0.0)
                for (int a = 0; a < 3; ++a) pos[l][a] += s.id[k] * b[k * 3 + a];
        for (int k = 0; k < d.nEx; ++k)
            if (s.ex[k] != 0.0)
                for (int a = 0; a < 3; ++a) pos[l][a] += s.ex[k] * b[(d.nId + k) * 3 + a];
    }
    return pos;
}

constexpr double kBehindSigma = 1e3; // a point behind the camera costs as much as one 1000 sigma off

struct Problem {
    const LmData* d;
    const std::vector<Obs>* views;
    double priorId, priorEx, huber;
    bool fitId, fitEx, fitFocal;
    int nId() const { return fitId ? d->nId : 0; }
    int nEx() const { return fitEx ? d->nEx : 0; }
    int params() const { return nId() + nEx() + 6 * int(views->size()) + (fitFocal ? 1 : 0); }
};

// Cost (IRLS-weighted) and, when JtJ is given, the normal equations, parameter order [id, ex, per view (dw, t), log f].
double accumulate(const Problem& pb, const State& s, std::vector<double>* JtJ, std::vector<double>* Jtr) {
    const LmData& d = *pb.d;
    const int C = d.nId + d.nEx, nI = pb.nId(), nE = pb.nEx(), P = pb.params();
    const std::vector<V3> pos = lmPositions(d, s);
    double cost = 0;
    std::vector<double> row(P);
    std::vector<int> nz;
    nz.reserve(P);
    for (size_t vi = 0; vi < pb.views->size(); ++vi) {
        const Obs& o = (*pb.views)[vi];
        const Pose& ps = s.poses[vi];
        const double f = o.cam.f * s.f;
        const int iPose = nI + nE + 6 * int(vi);
        for (int l = 0; l < d.n; ++l) {
            if (o.sigma[l] <= 0) continue;
            const V3 rp = mv(ps.R, pos[l]);
            const V3 pc = add(rp, ps.t);
            if (pc[2] < 1.0) { // behind or at the camera: a fixed large cost, so no step that pushes points there wins
                cost += 2.0 * pb.huber * (2.0 * kBehindSigma - pb.huber);
                continue;
            }
            const double iz = 1.0 / pc[2];
            const double uv[2] = {f * pc[0] * iz + o.cam.cx, f * pc[1] * iz + o.cam.cy};
            const double dd[2][3] = {{f * iz, 0, -f * pc[0] * iz * iz}, {0, f * iz, -f * pc[1] * iz * iz}};
            const double inv = 1.0 / o.sigma[l];
            for (int axis = 0; axis < 2; ++axis) {
                const double r = (uv[axis] - o.p[l][axis]) * inv;
                const double ar = std::fabs(r);
                const double w = ar <= pb.huber ? 1.0 : pb.huber / ar;
                // Huber: r^2 inside, 2k|r| - k^2 outside; its gradient is twice w * r * J, as is the prior's below.
                cost += ar <= pb.huber ? r * r : pb.huber * (2.0 * ar - pb.huber);
                if (!JtJ) continue;
                const double* dp = dd[axis];
                const V3 dR{dp[0] * ps.R[0] + dp[1] * ps.R[3] + dp[2] * ps.R[6],
                            dp[0] * ps.R[1] + dp[1] * ps.R[4] + dp[2] * ps.R[7],
                            dp[0] * ps.R[2] + dp[1] * ps.R[5] + dp[2] * ps.R[8]};
                nz.clear();
                const double* b = &d.basis[size_t(l) * C * 3];
                for (int k = 0; k < nI; ++k) {
                    row[k] = inv * (dR[0] * b[k * 3] + dR[1] * b[k * 3 + 1] + dR[2] * b[k * 3 + 2]);
                    nz.push_back(k);
                }
                for (int k = 0; k < nE; ++k) {
                    const double* e = b + (d.nId + k) * 3;
                    row[nI + k] = inv * (dR[0] * e[0] + dR[1] * e[1] + dR[2] * e[2]);
                    nz.push_back(nI + k);
                }
                // rotation, left update R <- exp(dw) R: d pc / d dw = -[rp]x, so d . (dw x rp) = dw . (rp x d)
                const V3 dw = cross(rp, V3{dp[0], dp[1], dp[2]});
                for (int a = 0; a < 3; ++a) {
                    row[iPose + a] = inv * dw[a];
                    row[iPose + 3 + a] = inv * dp[a];
                    nz.push_back(iPose + a);
                    nz.push_back(iPose + 3 + a);
                }
                if (pb.fitFocal) {
                    row[P - 1] = inv * (uv[axis] - (axis == 0 ? o.cam.cx : o.cam.cy)); // d / d log f
                    nz.push_back(P - 1);
                }
                for (int a : nz) {
                    (*Jtr)[a] += w * row[a] * r;
                    for (int c : nz) (*JtJ)[size_t(a) * P + c] += w * row[a] * row[c];
                }
            }
        }
    }
    auto prior = [&](int i, double val, double lam) {
        cost += lam * val * val;
        if (!JtJ) return;
        (*Jtr)[i] += lam * val;
        (*JtJ)[size_t(i) * P + i] += lam;
    };
    for (int k = 0; k < nI; ++k) prior(k, s.id[k], pb.priorId);
    for (int k = 0; k < nE; ++k) prior(nI + k, s.ex[k], pb.priorEx);
    return cost;
}

bool cholSolve(std::vector<double> A, std::vector<double> b, int n, std::vector<double>& x) {
    for (int j = 0; j < n; ++j) {
        double s = A[size_t(j) * n + j];
        for (int k = 0; k < j; ++k) s -= A[size_t(j) * n + k] * A[size_t(j) * n + k];
        if (!(s > 0)) return false;
        A[size_t(j) * n + j] = std::sqrt(s);
        for (int i = j + 1; i < n; ++i) {
            double t = A[size_t(i) * n + j];
            for (int k = 0; k < j; ++k) t -= A[size_t(i) * n + k] * A[size_t(j) * n + k];
            A[size_t(i) * n + j] = t / A[size_t(j) * n + j];
        }
    }
    for (int i = 0; i < n; ++i) {
        double t = b[i];
        for (int k = 0; k < i; ++k) t -= A[size_t(i) * n + k] * b[k];
        b[i] = t / A[size_t(i) * n + i];
    }
    for (int i = n - 1; i >= 0; --i) {
        double t = b[i];
        for (int k = i + 1; k < n; ++k) t -= A[size_t(k) * n + i] * b[k];
        b[i] = t / A[size_t(i) * n + i];
    }
    x = std::move(b);
    return true;
}

State applyStep(const Problem& pb, const State& s, const std::vector<double>& dx) {
    State n = s;
    const int nI = pb.nId(), nE = pb.nEx();
    for (int k = 0; k < nI; ++k) n.id[k] -= dx[k];
    for (int k = 0; k < nE; ++k) n.ex[k] -= dx[nI + k];
    for (size_t vi = 0; vi < s.poses.size(); ++vi) {
        const int i = nI + nE + 6 * int(vi);
        n.poses[vi].R = mm(rodrigues({-dx[i], -dx[i + 1], -dx[i + 2]}), s.poses[vi].R);
        for (int a = 0; a < 3; ++a) n.poses[vi].t[a] -= dx[i + 3 + a];
    }
    if (pb.fitFocal) n.f = std::clamp(s.f * std::exp(std::clamp(-dx.back(), -0.5, 0.5)), 0.25, 4.0);
    return n;
}

State levenberg(const Problem& pb, State s, int iterations, int* used = nullptr) {
    const int P = pb.params();
    double lambda = 1e-3;
    double cost = accumulate(pb, s, nullptr, nullptr);
    int it = 0;
    for (; it < iterations; ++it) {
        std::vector<double> JtJ(size_t(P) * P, 0.0), Jtr(P, 0.0);
        accumulate(pb, s, &JtJ, &Jtr);
        bool improved = false, converged = false;
        for (int tries = 0; tries < 10 && !improved; ++tries) {
            std::vector<double> A = JtJ, dx;
            for (int i = 0; i < P; ++i) A[size_t(i) * P + i] += lambda * (JtJ[size_t(i) * P + i] + 1e-9);
            if (!cholSolve(std::move(A), Jtr, P, dx)) {
                lambda *= 10;
                continue;
            }
            State n = applyStep(pb, s, dx);
            const double nc = accumulate(pb, n, nullptr, nullptr);
            if (nc < cost) {
                converged = (cost - nc) / cost < 1e-6;
                s = std::move(n);
                cost = nc;
                lambda = std::max(lambda * 0.3, 1e-7);
                improved = true;
            } else {
                lambda *= 10;
            }
        }
        if (!improved || converged) {
            ++it;
            break;
        }
    }
    s.cost = cost;
    if (used) *used = it;
    return s;
}

// The mean head facing the camera turned by `yawDeg`, placed so its landmarks' 2D centroid and spread match.
Pose initialPose(const LmData& d, const Obs& o, double yawDeg) {
    double cxo = 0, cyo = 0;
    int n = 0;
    for (int l = 0; l < d.n; ++l)
        if (o.sigma[l] > 0) cxo += o.p[l][0], cyo += o.p[l][1], ++n;
    if (n == 0) return {mm(kModelToCamera, rotY(yawDeg * M_PI / 180.0)), V3{0, 0, 40.0}};
    cxo /= n, cyo /= n;
    double spread = 0, s3 = 0;
    V3 c3{0, 0, 0};
    for (int l = 0; l < d.n; ++l)
        if (o.sigma[l] > 0) spread += std::hypot(o.p[l][0] - cxo, o.p[l][1] - cyo), c3 = add(c3, d.base[l]);
    spread = std::max(spread / n, 1e-3);
    c3 = mul(1.0 / n, c3);
    for (int l = 0; l < d.n; ++l)
        if (o.sigma[l] > 0) s3 += std::hypot(d.base[l][0] - c3[0], d.base[l][1] - c3[1]);
    s3 /= n;
    const double z = o.cam.f * s3 / spread;
    Pose p;
    p.R = mm(kModelToCamera, rotY(yawDeg * M_PI / 180.0));
    p.t = sub(V3{(cxo - o.cam.cx) * z / o.cam.f, (cyo - o.cam.cy) * z / o.cam.f, z}, mv(p.R, c3));
    return p;
}

// The robust scale of the whitened residuals (MAD), seen points only.
double residualScale(const LmData& d, const std::vector<Obs>& views, const State& s, double* rmsPx, int* seen) {
    const std::vector<V3> pos = lmPositions(d, s);
    std::vector<double> r;
    double sq = 0;
    for (size_t v = 0; v < views.size(); ++v) {
        const Obs& o = views[v];
        for (int l = 0; l < d.n; ++l) {
            if (o.sigma[l] <= 0) continue;
            const V3 pc = add(mv(s.poses[v].R, pos[l]), s.poses[v].t);
            if (pc[2] < 1.0) continue;
            const double f = o.cam.f * s.f;
            const double e[2] = {f * pc[0] / pc[2] + o.cam.cx - o.p[l][0], f * pc[1] / pc[2] + o.cam.cy - o.p[l][1]};
            for (double x : e) r.push_back(std::fabs(x) / o.sigma[l]);
            sq += e[0] * e[0] + e[1] * e[1];
        }
    }
    if (seen) *seen = int(r.size() / 2);
    if (rmsPx) *rmsPx = r.empty() ? 0.0 : std::sqrt(sq / double(r.size() / 2));
    if (r.empty()) return 1.0;
    std::nth_element(r.begin(), r.begin() + r.size() / 2, r.end());
    return 1.4826 * r[r.size() / 2];
}

bool toObs(const FaceLandmarkView& v, const FaceLandmarkTable& table, FaceLandmarkModel which, Obs& o, int& seen) {
    if (v.points.size() != table.points.size() || v.sigma.size() != table.points.size()) return false;
    if (!(v.camera.focal > 0) || !std::isfinite(v.camera.cx) || !std::isfinite(v.camera.cy)) return false;
    o.cam = {v.camera.focal, v.camera.cx, v.camera.cy};
    o.p.resize(v.points.size());
    o.sigma.assign(v.points.size(), 0.0);
    seen = 0;
    for (size_t l = 0; l < v.points.size(); ++l) {
        const float s = v.sigma[l];
        if (!(s > 0) || !std::isfinite(s) || !std::isfinite(v.points[l].x) || !std::isfinite(v.points[l].y)) continue;
        o.p[l] = {v.points[l].x, v.points[l].y};
        o.sigma[l] = double(s) * table.points[l].sigmaScale[int(which)];
        ++seen;
    }
    return true;
}

constexpr int kMinSeen = 50;

bool tableMatches(const GnmHeadModel& model, const FaceLandmarkTable& table) {
    if (table.points.size() != size_t(kFaceLandmarkCount) || model.expression.size() < 32) return false;
    for (const auto& p : table.points)
        if (size_t(p.vertex) >= model.vertexCount()) return false;
    return true;
}

bool optionsOk(const FaceFitOptions& o) {
    return std::isfinite(o.huber) && o.huber > 0 && std::isfinite(o.priorIdentity) && o.priorIdentity >= 0 &&
           std::isfinite(o.priorExpression) && o.priorExpression >= 0 &&
           (o.landmarks == FaceLandmarkModel::Small || o.landmarks == FaceLandmarkModel::Large);
}

bool poseOk(const Pose& p) {
    for (double x : p.R)
        if (!std::isfinite(x)) return false;
    return std::isfinite(p.t[0]) && std::isfinite(p.t[1]) && std::isfinite(p.t[2]) && p.t[2] > 1.0;
}

} // namespace

bool parseFaceLandmarkTable(const char* text, size_t size, const GnmHeadModel& model, FaceLandmarkTable& out,
                            std::string& error) {
    out.points.assign(kFaceLandmarkCount, {});
    std::vector<bool> got(kFaceLandmarkCount, false);
    std::istringstream in(text ? std::string(text, size) : std::string());
    std::string line;
    int rows = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        std::istringstream f(line);
        long i = -1, part = -1, pos = -1, flags = -1;
        float c[8];
        f >> i >> part >> pos >> flags;
        for (float& x : c) f >> x;
        const bool full = bool(f); // all 12 columns read
        std::string extra;
        if (!full || (f >> extra) || i < 0 || i >= kFaceLandmarkCount || got[size_t(i)] || flags < 0 || flags > 3 || part < 0 ||
            size_t(part) >= model.parts.size() || pos < 0 || pos >= long(model.parts[size_t(part)].vertexCount) ||
            size_t(model.parts[size_t(part)].firstVertex) + size_t(pos) >= model.vertexCount()) {
            error = "face landmark table: bad row " + std::to_string(rows + 1);
            return false;
        }
        for (float x : c)
            if (!std::isfinite(x)) {
                error = "face landmark table: bad number in row " + std::to_string(rows + 1);
                return false;
            }
        FaceLandmarkTable::Point& p = out.points[size_t(i)];
        p.vertex = model.parts[size_t(part)].firstVertex + uint32_t(pos);
        p.flags = uint8_t(flags);
        for (int m = 0; m < 2; ++m) {
            p.offset[m] = glm::vec3(c[m * 4], c[m * 4 + 1], c[m * 4 + 2]);
            p.sigmaScale[m] = c[m * 4 + 3];
            if (glm::length(p.offset[m]) > 5.0f || !(p.sigmaScale[m] > 0.05f && p.sigmaScale[m] < 20.0f)) {
                error = "face landmark table: calibration out of range in row " + std::to_string(rows + 1);
                return false;
            }
        }
        got[size_t(i)] = true;
        ++rows;
    }
    if (rows != kFaceLandmarkCount) {
        error = "face landmark table: " + std::to_string(rows) + " rows, expected " + std::to_string(kFaceLandmarkCount);
        return false;
    }
    return true;
}

const FaceLandmarkTable* faceLandmarkTable(std::string* error) {
    static std::once_flag once;
    static FaceLandmarkTable table;
    static std::string err;
    static bool ok = false;
    std::call_once(once, [] {
        const GnmHeadModel* m = gnmHeadModel(&err);
        if (!m) return;
        ok = parseFaceLandmarkTable(reinterpret_cast<const char*>(assets::faceLandmarkTableData),
                                    size_t(assets::faceLandmarkTableData_size), *m, table, err);
    });
    if (!ok && error) *error = err;
    return ok ? &table : nullptr;
}

FaceCamera defaultFaceCamera(int width, int height) {
    FaceCamera c;
    const float longer = float(std::max(width, height));
    c.focal = 0.5f * longer / std::tan(0.5f * 65.0f * float(M_PI) / 180.0f);
    c.cx = 0.5f * float(width), c.cy = 0.5f * float(height);
    return c;
}

bool fitGnmHeadToLandmarks(const GnmHeadModel& model, const FaceLandmarkTable& table,
                           const std::vector<FaceLandmarkView>& views, const FaceFitOptions& options,
                           FaceFitResult& result, std::string& error) {
    if (views.empty()) {
        error = "no pictures to fit";
        return false;
    }
    if (!tableMatches(model, table)) {
        error = "face landmark table and head model don't match";
        return false;
    }
    if (!optionsOk(options)) {
        error = "bad fit options";
        return false;
    }
    const int nId = std::clamp(options.identityCount, 0, int(model.identity.size()));
    const int nEx = options.fitExpression ? 32 : 0;
    const LmData d = lmData(model, table, nId, nEx, options.landmarks);
    std::vector<Obs> obs(views.size());
    bool enough = false;
    for (size_t v = 0; v < views.size(); ++v) {
        int seen = 0;
        if (!toObs(views[v], table, options.landmarks, obs[v], seen)) {
            error = "picture " + std::to_string(v + 1) + ": wrong number of points or no camera";
            return false;
        }
        enough = enough || seen >= kMinSeen;
    }
    if (!enough) {
        error = "too few face points were found";
        return false;
    }
    // Views with too few points take no part (their pose is still reported, from the start guess).
    std::vector<Obs> used;
    std::vector<size_t> usedIndex;
    for (size_t v = 0; v < obs.size(); ++v) {
        int n = 0;
        for (double s : obs[v].sigma) n += s > 0;
        if (n >= kMinSeen) used.push_back(obs[v]), usedIndex.push_back(v);
    }
    // Pose per view: a few yaw guesses on the mean head, keep the best.
    State s;
    s.id.assign(nId, 0.0);
    s.ex.assign(nEx, 0.0);
    for (const Obs& o : used) {
        Problem pp{&d, nullptr, 0, 0, double(options.huber), false, false, false};
        const std::vector<Obs> one{o};
        pp.views = &one;
        Pose best{};
        double bestCost = 1e300;
        for (double y : {-45.0, -20.0, 0.0, 20.0, 45.0}) {
            State r = s;
            r.poses = {initialPose(d, o, y)};
            r = levenberg(pp, r, 15);
            if (r.cost < bestCost && poseOk(r.poses[0])) bestCost = r.cost, best = r.poses[0];
        }
        if (!(bestCost < 1e300)) {
            error = "could not place the head in a picture";
            return false;
        }
        s.poses.push_back(best);
    }
    Problem pb{&d, &used, options.priorIdentity, options.priorExpression, double(options.huber), nId > 0, nEx > 0,
               options.fitFocal};
    int it1 = 0, it2 = 0;
    s = levenberg(pb, s, options.iterations, &it1);
    // The landmark model's sigmas are often too small overall: rescale them so the prior keeps its proper weight.
    const double k = residualScale(d, used, s, nullptr, nullptr);
    if (k > 1.0 && std::isfinite(k)) {
        for (Obs& o : used)
            for (double& sg : o.sigma) sg *= k;
        s = levenberg(pb, s, options.iterations, &it2);
    }
    double rms = 0;
    int seen = 0;
    residualScale(d, used, s, &rms, &seen);

    result = {};
    result.params.identity.assign(model.identity.size(), 0.0f);
    result.params.expression.assign(model.expression.size(), 0.0f);
    for (int i = 0; i < nId; ++i) result.params.identity[i] = float(std::clamp(s.id[i], -double(kGnmParamLimit), double(kGnmParamLimit)));
    for (int i = 0; i < nEx; ++i) result.params.expression[i] = float(std::clamp(s.ex[i], -double(kGnmParamLimit), double(kGnmParamLimit)));
    result.poses.resize(views.size());
    for (size_t v = 0; v < obs.size(); ++v) {
        const auto at = std::find(usedIndex.begin(), usedIndex.end(), v);
        result.poses[v] = fromPose(at != usedIndex.end() ? s.poses[size_t(at - usedIndex.begin())] : initialPose(d, obs[v], 0.0));
    }
    result.focalScale = float(s.f);
    result.rmsPixels = float(rms);
    result.seenPoints = seen;
    result.iterations = it1 + it2;
    return true;
}

bool fitGnmHeadExpressionFrame(const GnmHeadModel& model, const FaceLandmarkTable& table, const FaceLandmarkView& view,
                               const std::vector<float>& identity, const FaceFitOptions& options, FacePose& pose,
                               std::vector<float>& expression, int iterations) {
    if (!tableMatches(model, table) || !optionsOk(options)) return false;
    const int nId = int(model.identity.size()), nEx = 32;
    const LmData d = lmData(model, table, nId, nEx, options.landmarks);
    std::vector<Obs> obs(1);
    int seen = 0;
    if (!toObs(view, table, options.landmarks, obs[0], seen) || seen < kMinSeen) return false;
    State s;
    s.id.assign(nId, 0.0);
    for (int i = 0; i < nId && i < int(identity.size()); ++i) s.id[i] = identity[i];
    s.ex.assign(nEx, 0.0);
    for (int i = 0; i < nEx && i < int(expression.size()); ++i) s.ex[i] = expression[i];
    s.poses = {toPose(pose)};
    if (!poseOk(s.poses[0])) s.poses[0] = initialPose(d, obs[0], 0.0); // no usable warm start
    Problem pb{&d, &obs, options.priorIdentity, options.priorExpression, double(options.huber), false, true, false};
    s = levenberg(pb, s, std::max(1, iterations));
    if (!poseOk(s.poses[0])) return false;
    expression.assign(model.expression.size(), 0.0f);
    for (int i = 0; i < nEx; ++i) expression[i] = float(std::clamp(s.ex[i], -double(kGnmParamLimit), double(kGnmParamLimit)));
    pose = fromPose(s.poses[0]);
    return true;
}

void projectFaceLandmarks(const GnmHeadModel& model, const FaceLandmarkTable& table, const GnmHeadParams& params,
                          const FacePose& pose, const FaceCamera& camera, FaceLandmarkModel landmarks,
                          std::vector<glm::vec2>& out) {
    std::vector<glm::vec3> v;
    evaluateGnmHead(model, params, v);
    out.assign(table.points.size(), glm::vec2(NAN, NAN));
    if (int(landmarks) < 0 || int(landmarks) > 1) return;
    for (size_t l = 0; l < table.points.size(); ++l) {
        if (table.points[l].vertex >= v.size()) continue;
        const glm::vec3 p = v[table.points[l].vertex] + table.points[l].offset[int(landmarks)];
        const glm::vec3 c = pose.rotation * p + pose.translation;
        out[l] = c.z > 1e-3f ? glm::vec2(camera.focal * c.x / c.z + camera.cx, camera.focal * c.y / c.z + camera.cy)
                             : glm::vec2(NAN, NAN);
    }
}

bool parseFaceLandmarksJson(const std::string& text, std::vector<FaceLandmarkView>& views, FaceLandmarkModel& which,
                            std::string& error) {
    views.clear();
    if (text.size() > kFaceLandmarksMaxBytes) {
        error = "landmarks: larger than 4 MiB";
        return false;
    }
    Json j;
    if (!Json::parse(text, j, error) || !j.isObject()) {
        error = "landmarks: not a JSON object" + (error.empty() ? std::string() : " (" + error + ")");
        return false;
    }
    if (j.has("model") && !j["model"].isString()) {
        error = "landmarks: model must be \"GLR v4 small\" or \"GLR v4 large\"";
        return false;
    }
    const std::string model = j.has("model") ? j["model"].asString() : std::string("GLR v4 small");
    if (model == "GLR v4 small") which = FaceLandmarkModel::Small;
    else if (model == "GLR v4 large") which = FaceLandmarkModel::Large;
    else {
        error = "landmarks: model must be \"GLR v4 small\" or \"GLR v4 large\"";
        return false;
    }
    const double w = j["image"]["w"].asNumber(0.0), h = j["image"]["h"].asNumber(0.0);
    if (!(w >= 16 && w <= 32768 && h >= 16 && h <= 32768)) {
        error = "landmarks: image.w and image.h must be 16..32768 pixels";
        return false;
    }
    FaceCamera cam = defaultFaceCamera(int(w), int(h));
    if (j.has("camera")) {
        const Json& c = j["camera"];
        cam.focal = float(c["f"].asNumber(0.0));
        cam.cx = float(c["cx"].asNumber(0.5 * w));
        cam.cy = float(c["cy"].asNumber(0.5 * h));
        if (!(cam.focal > 1.0f && cam.focal < 1e6f) || !std::isfinite(cam.cx) || !std::isfinite(cam.cy)) {
            error = "landmarks: camera.f must be a focal length in pixels";
            return false;
        }
    }
    const Json& frames = j["frames"];
    if (!frames.isArray() || frames.size() < 1 || frames.size() > size_t(kFaceLandmarksMaxFrames)) {
        error = "landmarks: frames must hold 1-16 frames";
        return false;
    }
    for (size_t f = 0; f < frames.size(); ++f) {
        const Json& pts = frames[f]["points"];
        if (!pts.isArray() || pts.size() > size_t(kFaceLandmarkCount)) {
            error = "landmarks: frame " + std::to_string(f + 1) + " needs a points list of up to 729";
            return false;
        }
        FaceLandmarkView v;
        v.camera = cam;
        v.points.assign(kFaceLandmarkCount, glm::vec2(NAN, NAN));
        v.sigma.assign(kFaceLandmarkCount, 0.0f);
        std::vector<bool> got(kFaceLandmarkCount, false);
        for (size_t k = 0; k < pts.size(); ++k) {
            const Json& p = pts[k];
            const double i = p["i"].asNumber(-1.0), s = p["sigma"].asNumber(0.0);
            const Json& uv = p["uv"];
            if (!(i >= 0 && i < kFaceLandmarkCount && i == std::floor(i)) || !uv.isArray() || uv.size() != 2 ||
                !uv[0].isNumber() || !uv[1].isNumber() || !(s >= 1e-3 && s < 1e4) ||
                !(std::fabs(uv[0].asNumber()) < 1e6 && std::fabs(uv[1].asNumber()) < 1e6) || got[size_t(i)]) {
                error = "landmarks: frame " + std::to_string(f + 1) + ", point " + std::to_string(k + 1) +
                        " needs a new i (0-728), uv [x, y] within the picture's reach and sigma 0.001-10000";
                return false;
            }
            v.points[size_t(i)] = glm::vec2(float(uv[0].asNumber()), float(uv[1].asNumber()));
            v.sigma[size_t(i)] = float(s);
            got[size_t(i)] = true;
        }
        views.push_back(std::move(v));
    }
    return true;
}

void registerFaceFitCommands(CommandRegistry& registry) {
    using T = ParamSpec::Type;
    registry.add({"parametric_head_from_landmarks",
                  "New scene from the Parametric Head fitted to dense face points (Google GLR v4's 729 landmarks, "
                  "one or more pictures of the same face from different sides), all on this computer. Only use "
                  "points from pictures of yourself or of someone who agreed. One front picture gives the face's "
                  "proportions; add side or three-quarter views for the profile (nose, brow and chin depth). The "
                  "head stays reshapeable (parametric_head_shape) until you divide or sculpt.",
                  {{"landmarks", T::String,
                    "The points as JSON: {\"model\": \"GLR v4 small\" or \"GLR v4 large\", \"image\": {\"w\", \"h\"}, "
                    "\"camera\": {\"f\", \"cx\", \"cy\"} (optional, pixels), \"frames\": [{\"points\": [{\"i\": 0-728, "
                    "\"uv\": [x, y], \"sigma\": pixels}]}]} (one frame per picture).",
                    true},
                   {"relaxed", T::Bool,
                    "The pictures show a relaxed face with the mouth closed (default true): the expression is held "
                    "near neutral so it doesn't take up face shape.",
                    false}},
                  [](Document& doc, const Args& a) -> CommandResult {
                      std::string error;
                      const GnmHeadModel* model = gnmHeadModel(&error);
                      const FaceLandmarkTable* table = model ? faceLandmarkTable(&error) : nullptr;
                      if (!table) return {false, error};
                      std::vector<FaceLandmarkView> views;
                      FaceFitOptions o;
                      if (!parseFaceLandmarksJson(argString(a, "landmarks"), views, o.landmarks, error))
                          return {false, error};
                      o.priorExpression = argBool(a, "relaxed", true) ? 16.0f : 4.0f;
                      FaceFitResult r;
                      if (!fitGnmHeadToLandmarks(*model, *table, views, o, r, error)) return {false, error};
                      if (!newGnmHead(doc, r.params, 0, error)) return {false, error};
                      char buf[160];
                      std::snprintf(buf, sizeof buf,
                                    "Parametric Head fitted to %zu picture%s (%d points, %.1f px off on average)%s",
                                    views.size(), views.size() == 1 ? "" : "s", r.seenPoints, r.rmsPixels,
                                    views.size() == 1 ? "; one picture is a rough likeness" : "");
                      return {true, buf};
                  }});
}

} // namespace sf
