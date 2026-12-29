#include "rigid_math.hpp"
#include <algorithm>
#include <limits>

namespace gametools::building {
namespace {

using detail::quat;
using math::rotate_unit;

LocalPoint add(LocalPoint a, LocalPoint b) noexcept {
    return {a[0]+b[0], a[1]+b[1], a[2]+b[2]};
}

LocalPoint subtract(LocalPoint a, LocalPoint b) noexcept {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}

bool valid_grip(LocalPoint p) noexcept {
    return std::abs(p[0]) <= 1. && std::abs(p[1]) <= 1. && std::abs(p[2]) <= 1.;
}

bool unit(LocalPoint p) noexcept {
    return std::abs(detail::dot(p,p)-1.) <= 1.e-6;
}

LocalPoint tangent(LocalPoint p, LocalPoint normal) noexcept {
    const double depth = detail::dot(p,normal);
    for (int i = 0; i < 3; ++i) p[i] -= depth*normal[i];
    return p;
}

// 同一组实体可投到宿主轴求接触，也可投回原稿轴记录抓点。原稿原点无须落在实体上。
struct GroupFrame {
    math::Quat rotation;
    LocalPoint center, half;

    LocalPoint position(LocalPoint grip) const noexcept {
        for (int i = 0; i < 3; ++i) grip[i] = center[i] + grip[i]*half[i];
        return rotate_unit(rotation,grip);
    }
    Grip locate(LocalPoint position) const noexcept {
        auto point = subtract(rotate_unit(math::conjugate(rotation),position),center);
        for (int i = 0; i < 3; ++i) point[i] = std::clamp(point[i]/half[i],-1.,1.);
        return {point,half};
    }
};

// 完整件和多盒件共享同一坐标变换，保持原构件的索引和格点基准。
template<class Visit>
void visit_boxes(const PoseMember& m, Visit visit) noexcept {
    if (m.regions.empty()) return visit(LocalPoint{},m.half);
    for (const auto& box : m.regions)
        visit(rotate_unit(quat(m.pose.rotation),box.center),box.half);
}

std::optional<GroupFrame> project_group(std::span<const PoseMember> members, LocalRotation rotation) noexcept {
    if (members.empty() || !detail::valid_pose({{},rotation})) return std::nullopt;
    const auto inverse = math::conjugate(quat(rotation));
    std::optional<detail::Bounds> bounds;
    for (const auto& m : members) {
        if (!detail::valid_member(m)) return std::nullopt;
        const auto q = math::multiply(inverse,quat(m.pose.rotation));
        visit_boxes(m,[&](LocalPoint offset, LocalPoint half) {
            const auto p = rotate_unit(inverse,add(m.pose.center,offset));
            if (!bounds) bounds.emplace(p);
            bounds->include(p,detail::rotated_half(q,half));
        });
    }
    const auto center = bounds->center(), half = subtract(bounds->high,center);
    if (!detail::finite(center) || !detail::valid_half(half)) return std::nullopt;
    return GroupFrame{quat(rotation),center,half};
}

// 两条切轴互相独立。中段跟随命中点，外段展开到只搭一格，再吸向中心、齐边或端点。
double slide(double hit, double host, double held, bool joined, const FaceAlignment& settings) noexcept {
    const double reach = host + held - 2*std::min({settings.pitch*.5, host, held});
    double distance = std::min(std::abs(hit), host);
    // 窄支座只分左、中、右三区。整组跟随命中方向伸出，内部接缝不触发外伸。
    if (host <= settings.pitch*.5 && held > host)
        return joined || distance <= slide_start(host,settings.pitch) ? 0. : std::copysign(reach,hit);
    if (!joined && reach > host) {
        const double from = std::max(slide_start(host,settings.pitch),host-held);
        if (distance > from) distance = from + (reach-from)*((distance-from)/(host-from));
    }
    const double flush = std::abs(host-held);
    const double key = distance*2 <= flush ? 0 : distance*2 <= reach+flush ? flush : reach;
    if ((!joined || key <= host) && std::abs(distance-key) <= settings.snap_radius) distance = key;
    return std::copysign(std::min(distance, reach), hit);
}

// 只需比较投影两侧的格点。半格分界处保留两侧，由整组的排序规则打破平局。
template<class Visit>
void bracket(const AnchorRow& row, double z, Visit visit) {
    if (row.count == 1 || z <= row.first[2]) return visit(row.first);
    const double index = (z-row.first[2])/row.pitch;
    if (index >= row.count-1) return visit(row.at(row.count-1));
    if (!std::isfinite(index)) return;
    const auto i = static_cast<std::int32_t>(index);
    visit(row.at(i));
    visit(row.at(i+1));
}

// 格心恰好重合时也要保留两侧。两列都只取局部邻格，不展开格列的笛卡尔积。
template<class Visit>
void adjacent(const AnchorRow& row, double z, Visit visit) {
    const auto i = row.nearest_index(z);
    if (i > 0) visit(row.at(i-1));
    visit(row.at(i));
    if (i+1 < row.count) visit(row.at(i+1));
}

// 两列等距接点的最近对。固定任一列的端点时直接向另一列投影。
// 内部最优点在两个格号的和、差方向上均不能再靠近。两方向正交，故其格号
// 离连续交点各不超过一格。平行时两列格距相同，等效接点直接取光标附近。
template<class Visit>
void project_row(const AnchorRow& host, double hit_z, int depth, LocalPoint a, LocalPoint b, Visit visit) {
    const int across = 1-depth; // 宿主格列沿 Z，另一切轴为 X 或 Y。
    const auto axis = subtract(b,a);
    if (axis[across] == 0.) {
        const auto [lo,hi] = std::minmax(a[2],b[2]);
        return bracket(host,std::clamp(hit_z,lo,hi),visit);
    }
    visit(host.nearest(hit_z)); // 近乎平行时也可在浮点容差内优先鼠标附近。
    bracket(host,a[2],visit);
    bracket(host,b[2],visit);
    visit(host.first);
    visit(host.at(host.count-1));
    bracket(host,a[2] + (host.first[across]-a[across]) * axis[2] / axis[across],visit);
}

double projected_radius(LocalPoint local_normal, LocalPoint half) noexcept {
    for (auto& v : local_normal) v = std::abs(v);
    return detail::dot(local_normal, half);
}

// 从贴近宿主的一端量起，只保留高差不超过截面半厚的侧格。斜度越大可用行越短，
// 最后一格也放不下时才以端心接合。空行表示本成员在接触层外，nullopt 表示参数非法。
std::optional<AnchorRow> contact_row(const PoseMember& m, LocalPoint normal, double inset, const FaceAlignment& s) noexcept {
    const int side = primary_side(normal);
    const double slope = std::abs(normal[2]);
    const bool outer = inset <= s.tolerance;
    const bool tilted = slope > 1.e-8 && std::abs(side) != 3;
    if (!outer && !tilted) return AnchorRow{};
    const double thickness = std::abs(normal[0])*m.half[0] + std::abs(normal[1])*m.half[1];
    if (!outer && inset >= thickness) return AnchorRow{};
    auto row = face_anchors(m.half,m.start,side,s.pitch,s.grid_epsilon);
    if (!row || !tilted) return row;
    const double reach = (thickness+s.tolerance-inset)/slope - .5*s.pitch;
    const bool high = normal[2] > 0.;
    const double far = m.half[2] + (high ? -row->first[2] : row->at(row->count-1)[2]);
    if (far <= reach) return row;
    const double trim = std::ceil((far-reach)/s.pitch);
    if (trim >= row->count) {
        if (!outer) return AnchorRow{};
        return face_anchors(m.half,m.start,high ? 3 : -3,s.pitch,s.grid_epsilon);
    }
    if (high) row->first = row->at(static_cast<std::int32_t>(trim));
    row->count -= static_cast<std::int32_t>(trim);
    return row;
}

struct FaceChoice {
    LocalPoint seat, pin;
    double score, distance, gap;
    bool grid = false; // 来自接点格列的解本身就是格心，连续投影另查最近格心。

    LocalPoint shift() const noexcept { return subtract(seat,pin); }
    bool precedes(const FaceChoice& other, double eps) const noexcept {
        if (score > other.score+eps) return false;
        if (score < other.score-eps) return true;
        if (distance > other.distance+eps) return false;
        return distance < other.distance-eps || gap < other.gap;
    }
};

// 首选固定后再找邻位。不同成员或不同格对产生相同平移时，只保留更好的接点。
struct FaceChoices {
    std::array<FaceChoice,max_face_matches> items;
    std::size_t count = 0;

    void insert(FaceChoice next, std::size_t capacity, const FaceAlignment& settings) noexcept {
        if (capacity == 1) {
            if (!count || next.precedes(items[0],settings.score_epsilon)) items[0] = next;
            count = 1;
            return;
        }
        const auto shift = next.shift();
        const double radius = std::sqrt(2.)*settings.pitch + settings.tolerance;
        std::size_t pos = 0;
        for (; pos < count; ++pos) {
            const auto d = subtract(shift,items[pos].shift());
            const double d2 = detail::dot(d,d);
            if (!pos && d2 > radius*radius) return;
            if (d2 <= settings.tolerance*settings.tolerance) {
                if (!pos || !next.precedes(items[pos],settings.score_epsilon)) return;
                break;
            }
        }
        if (pos == count) {
            if (count < capacity) ++count;
            else {
                --pos;
                if (!next.precedes(items[pos],settings.score_epsilon)) return;
            }
        }
        while (pos > 1 && next.precedes(items[pos-1],settings.score_epsilon)) {
            items[pos] = items[pos-1];
            --pos;
        }
        items[pos] = next;
    }
};

} // namespace

std::optional<LocalPoint> exposed_face_point(
    std::span<const LocalBox> regions, LocalPoint hit, int side, double tolerance) noexcept {
    if (!side || side < -3 || side > 3 || !detail::finite(hit) ||
        !std::isfinite(tolerance) || tolerance < 0.) return std::nullopt;
    const int axis = std::abs(side)-1, u = (axis+1)%3, v = (axis+2)%3;
    const double sign = side > 0 ? 1. : -1.;
    // 棱上可能同时命中多个盒。以命中点为中心标记切平面的四个象限，只保留内侧有料且外侧空的方向。
    unsigned inside = 0, outside = 0;
    LocalPoint seats[4]{};
    for (const auto& box : regions) {
        if (!detail::finite(box.center) || !detail::valid_half(box.half)) return std::nullopt;
        const auto d = subtract(hit,box.center);
        if (std::abs(d[axis]) > box.half[axis]+tolerance || std::abs(d[u]) > box.half[u]+tolerance ||
            std::abs(d[v]) > box.half[v]+tolerance) continue;
        const double gap = box.half[axis]-sign*d[axis];
        auto p = hit;
        p[axis] = box.center[axis]+sign*box.half[axis];
        p[u] = std::clamp(p[u],box.center[u]-box.half[u],box.center[u]+box.half[u]);
        p[v] = std::clamp(p[v],box.center[v]-box.half[v],box.center[v]+box.half[v]);
        if (!std::isfinite(p[axis])) return std::nullopt;
        for (int i = 0; i < 4; ++i) {
            if ((i & 1 ? d[u] : -d[u]) >= box.half[u]-tolerance ||
                (i & 2 ? d[v] : -d[v]) >= box.half[v]-tolerance) continue;
            if (gap > tolerance) outside |= 1u << i;
            else {
                inside |= 1u << i;
                seats[i] = p;
            }
        }
    }
    for (int i = 0; i < 4; ++i)
        if (inside & ~outside & (1u << i)) return seats[i];
    return std::nullopt;
}

std::optional<LocalRotation> surface_frame(LocalPoint up, LocalRotation reference) noexcept {
    if (!unit(up) || !detail::valid_pose({{},reference})) return std::nullopt;
    const auto base = quat(reference);
    const auto n = rotate_unit(math::conjugate(base),up);
    const double length = std::hypot(n[0],n[1]);
    if (length <= 1.e-12 && n[2] >= 0.) return reference;
    math::Quat turn{1,0,0,0};
    if (length > 1.e-12) {
        const double half = .5*std::atan2(length,n[2]);
        const double scale = std::sin(half)/length;
        turn = {-n[1]*scale,n[0]*scale,0.,std::cos(half)};
    }
    const auto q = math::multiply(base,turn);
    return LocalRotation{q.x,q.y,q.z,q.w};
}

LocalPoint tilt_axis(LocalRotation rotation, bool prefer_y) noexcept {
    if (!detail::valid_pose({{},rotation})) return {};
    const auto q = quat(rotation);
    const auto z = rotate_unit(q,{0,0,1});
    const double length = std::hypot(z[0],z[1]);
    if (length <= 1.e-8) return rotate_unit(q,prefer_y ? LocalPoint{-1,0,0} : LocalPoint{0,1,0});
    return {-z[1]/length,z[0]/length,0.};
}

std::optional<RigidPose> transform_pose(const RigidPose& member, const RigidPose& frame, bool mirror_y) noexcept {
    if (!detail::valid_pose(member) || !detail::valid_pose(frame)) return std::nullopt;
    auto center = member.center;
    auto rotation = quat(member.rotation);
    if (mirror_y) {
        center[1] = -center[1];
        rotation = math::mirror_y(rotation);
    }
    const auto spin = quat(frame.rotation);
    center = add(frame.center, rotate_unit(spin, center));
    if (!detail::finite(center)) return std::nullopt;
    const auto q = math::multiply(spin, rotation);
    return RigidPose{center, {q.x, q.y, q.z, q.w}};
}

LocalPoint slide_grip(Grip grip, LocalPoint delta, LocalPoint normal) noexcept {
    if (!valid_grip(grip.point) || !detail::valid_half(grip.half) || !detail::finite(delta) ||
        !unit(normal)) return grip.point;
    const auto move = tangent(delta,normal);
    if (!detail::finite(move)) return grip.point;
    for (int i = 0; i < 3; ++i)
        grip.point[i] = std::clamp(grip.point[i] - move[i]/grip.half[i],-1.,1.);
    return grip.point;
}

static std::size_t solve_face(std::span<const PoseMember> members, const MountFace& face,
                              FaceAlignment settings, std::span<FaceMatch> out, bool need_grip) noexcept {
    if (out.empty() || members.empty() || !detail::valid_pose(face.host) || !detail::valid_half(face.half) ||
        !face.side || face.side < -3 || face.side > 3 || !detail::finite(face.hit) || !detail::finite(face.seat) ||
        !std::isfinite(settings.pitch) || settings.pitch <= 0 ||
        !std::isfinite(settings.snap_radius) || settings.snap_radius < 0 ||
        !std::isfinite(settings.tolerance) || settings.tolerance < 0 ||
        !std::isfinite(settings.grid_epsilon) || settings.grid_epsilon < 0 ||
        !std::isfinite(settings.score_epsilon) || settings.score_epsilon < 0 ||
        !detail::valid_pose({{},settings.rotation}) || (settings.grip && !valid_grip(*settings.grip))) return 0;
    const int depth = std::abs(face.side)-1;
    if (const auto* r = face.row; r && (!face.seats.empty() || r->count <= 0 || r->pitch != settings.pitch ||
        (depth == 2 && r->count > 1) || !detail::finite(r->first) || !detail::finite(r->at(r->count-1))))
        return 0;
    for (const auto& seat : face.seats)
        if (!detail::finite(seat)) return 0;

    // 先在宿主局部轴上投影整组，不让组的原点或成员顺序决定抓点。
    const auto host = project_group(members,face.host.rotation);
    if (!host) return 0;
    const auto axes = host->rotation;
    const auto inverse = math::conjugate(axes);
    std::optional<GroupFrame> local;
    LocalPoint requested{};
    if (settings.grip || need_grip) {
        local = settings.rotation == face.host.rotation ? host : project_group(members,settings.rotation);
        if (!local) return 0;
        if (settings.grip) requested = rotate_unit(inverse,local->position(*settings.grip));
    }
    const auto inward = face_normal(-face.side);
    const auto middle = host->center;
    const double limit = detail::dot(middle,inward)+host->half[depth];
    // 先由连续命中点确定期望平移。宿主格点切换不改变目标，也不剔除上一格的合法解。
    LocalPoint target{};
    bool exact = true;
    if (!settings.grip) {
        for (int i = 0; i < 3; ++i) {
            if (i == depth) continue;
            const double offset = slide(face.hit[i],face.half[i],host->half[i],face.joined[i],settings);
            target[i] = offset-middle[i];
            // 宽面上的自由滑动仍选邻格，居中和窄支座两端才直接取几何位置。
            if (face.half[i] > settings.pitch*.5 && std::abs(offset) > settings.tolerance) exact = false;
        }
        if (!detail::finite(target)) return 0;
    }

    const auto cursor = subtract(face.hit,middle);
    const auto error = [depth](LocalPoint a, LocalPoint b) {
        auto delta = subtract(a,b);
        delta[depth] = 0;
        return detail::dot(delta,delta);
    };
    FaceChoices choices;
    std::optional<FaceChoice> anchor;
    LocalPoint chosen{};
    if (exact) {
        chosen = face.row ? face.row->nearest(face.hit[2]) : face.seat;
        if (!face.seats.empty())
            chosen = std::ranges::min(face.seats,{},[&](LocalPoint p) { return error(p,face.hit); });
        if (!settings.grip) requested = subtract(chosen,target);
    }
    const auto scan_row = [&](LocalPoint center, math::Quat q, const AnchorRow& row, std::size_t capacity) {
        const auto pin = [&](LocalPoint p) { return add(center,rotate_unit(q,p)); };
        const auto along = rotate_unit(q,{0,0,1});
        auto axis = along;
        axis[depth] = 0.;
        const auto first = pin(row.first);
        if (settings.grip || (need_grip && exact && capacity == 1)) {
            // 斜接仍受可搭接的格列两端约束，列内连续移动，避免在半格处来回跳动。
            const double z = row.count == 1 ? row.first[2] :
                row.first[2]+detail::dot(subtract(requested,first),axis)/detail::dot(axis,axis);
            // 自动居中和手调共用已裁剪的格列。自动只记录最近格心，不移动几何抓点。
            const auto grid_pin = pin(row.nearest(z));
            const FaceChoice candidate{chosen,grid_pin,error(grid_pin,requested),0.,0.,true};
            if (std::isfinite(candidate.score) && (!anchor || candidate.precedes(*anchor,settings.score_epsilon)))
                anchor = candidate;
            if (settings.grip) {
                auto point = row.first;
                point[2] = std::clamp(z,point[2],row.at(row.count-1)[2]);
                const auto p = pin(point);
                const double score = error(p,requested);
                if (std::isfinite(score)) choices.insert({chosen,p,score,0.,0.},1,settings);
                return;
            }
        }
        // 在切面上按原格距选格，接合用真实姿态。跨过水平时，截面微小偏移不会让中间两格换边。
        auto origin = first;
        if (row.first[0] != 0. || row.first[1] != 0.) {
            const double length = std::sqrt(detail::dot(axis,axis));
            for (auto& x : axis) x /= length;
            const double shift = detail::dot(subtract(first,center),axis);
            for (int i = 0; i < 3; ++i) origin[i] -= shift*axis[i];
        } else axis = {};
        const auto grid = [&](double z) {
            return add(origin,{axis[0]*z,axis[1]*z,axis[2]*z});
        };
        const bool neighbors = capacity > 1;
        const auto shift = neighbors ? choices.items[0].shift() : target;
        const auto projected = add(neighbors ? first : origin,shift);
        const auto visit = [&](LocalPoint seat) {
            const auto consider = [&](LocalPoint p) {
                const auto move = subtract(seat,grid(p[2]));
                const double score = error(move,target);
                if (!std::isfinite(score) || (choices.count == capacity &&
                    score > choices.items[capacity-1].score+settings.score_epsilon)) return;
                const double distance = error(move,cursor), gap = error(seat,face.hit);
                if (std::isfinite(distance) && std::isfinite(gap))
                    choices.insert({seat,pin(p),score,distance,gap,true},capacity,settings);
            };
            const auto delta = subtract(seat,projected);
            if (neighbors) adjacent(row,row.first[2]+detail::dot(delta,along),consider);
            else bracket(row,detail::dot(delta,axis),consider);
        };
        if (face.row && face.row->count > 1) {
            const auto last = row.at(row.count-1);
            if (neighbors) {
                project_row(*face.row,face.hit[2],depth,projected,add(shift,pin(last)),
                            [&](LocalPoint p) { adjacent(*face.row,p[2],visit); });
            } else {
                project_row(*face.row,face.hit[2],depth,add(shift,grid(row.first[2])),
                            add(shift,grid(last[2])),visit);
            }
        } else if (!face.seats.empty()) {
            for (const auto& seat : face.seats) visit(seat);
        } else visit(face.row ? face.row->first : face.seat);
    };
    // 首选沿用连续光标的投影。仅在调用方需要邻位时，以首选的真实平移再查一次。
    const auto scan = [&](const PoseMember& m, std::size_t capacity) {
        const auto center = rotate_unit(inverse, m.pose.center);
        const auto q = math::multiply(inverse, quat(m.pose.rotation));
        const auto normal = rotate_unit(math::conjugate(q), inward);
        const auto reach = limit-detail::dot(center,inward);
        // 偶数格的几何中心可能落在两格之间。窄面自动对齐和手调共用真实外表面投影，
        // 自动只接受目标位置确有实体的解，空洞仍由格列搜索选择最近的支撑。
        if (exact && capacity == 1) {
            const int side = primary_side(normal);
            const int axis = std::abs(side)-1;
            if (std::abs(normal[axis]) > 1.-1.e-12) {
                const auto target_pin = rotate_unit(math::conjugate(q),subtract(requested,center));
                const auto project = [&](LocalPoint c, LocalPoint half) {
                    const double edge = c[axis] + std::copysign(half[axis],normal[axis]);
                    if (std::abs(edge*normal[axis]-reach) > settings.tolerance) return;
                    auto point = target_pin;
                    for (int i = 0; i < 3; ++i) point[i] = std::clamp(point[i],c[i]-half[i],c[i]+half[i]);
                    point[axis] = edge;
                    const auto p = add(center,rotate_unit(q,point));
                    const double score = error(p,requested);
                    if (std::isfinite(score) && (settings.grip || score <= settings.tolerance*settings.tolerance))
                        choices.insert({chosen,p,score,0.,0.},1,settings);
                };
                if (m.regions.empty()) project({},m.half);
                else for (const auto& box : m.regions) project(box.center,box.half);
            }
        }
        if (!m.regions.empty()) {
            // 待放件沿接合轴被截空时，最外层余盒的切面才是抓取面。组内更深处的盒缝不能参与。
            const int side = primary_side(normal);
            const int axis = std::abs(side)-1;
            if (std::abs(normal[axis]) > 1.-1.e-12 && reach < m.half[axis]-settings.tolerance) {
                for (const auto& box : m.regions) {
                    const double level = detail::dot(box.center,normal)+projected_radius(normal,box.half);
                    if (std::abs(level-reach) > settings.tolerance) continue;
                    auto pin = face_normal(side);
                    pin[axis] *= box.half[axis];
                    scan_row(add(center,rotate_unit(q,box.center)),q,{pin,settings.pitch,1},capacity);
                }
                return true;
            }
        }
        const double inset = std::max(0.,reach-projected_radius(normal,m.half));
        const auto source = contact_row(m,normal,inset,settings);
        if (!source) return false;
        if (!source->count) return true;
        if (m.regions.empty()) scan_row(center,q,*source,capacity);
        else for (const auto& box : m.regions) {
            // 将原料格列裁到每块余料，不在盒缝上制造新接点。
            auto row = *source;
            if (std::abs(row.first[0]-box.center[0]) > box.half[0]+settings.tolerance ||
                std::abs(row.first[1]-box.center[1]) > box.half[1]+settings.tolerance) continue;
            const double lo = box.center[2]-box.half[2]-settings.tolerance;
            const double hi = box.center[2]+box.half[2]+settings.tolerance;
            const auto begin = row.nearest_index(lo), end = row.nearest_index(hi);
            const auto first = begin + (row.at(begin)[2] < lo);
            const auto last = end - (row.at(end)[2] > hi);
            if (first > last) continue;
            row.first = row.at(first);
            row.count = last-first+1;
            scan_row(center,q,row,capacity);
        }
        return true;
    };
    for (const auto& m : members)
        if (!scan(m,1)) return 0;
    if (!choices.count) return 0;
    const auto capacity = std::min(choices.items.size(),out.size());
    if (!settings.grip && capacity > 1)
        for (const auto& m : members)
            if (!scan(m,capacity)) return 0;

    std::array<FaceMatch,max_face_matches> matches;
    for (std::size_t i = 0; i < choices.count; ++i) {
        auto choice = choices.items[i];
        // 边缘也按同一半径轻吸附，允许抓点停在末格格心和实际边界之间。
        if (settings.grip && anchor && settings.snap_radius > 0.) {
            const auto delta = subtract(anchor->pin,choice.pin);
            bool close = true;
            for (int j = 0; j < 3; ++j)
                if (j != depth && std::abs(delta[j]) > settings.snap_radius) close = false;
            if (close) choice = *anchor;
        }
        const auto offset = add(face.host.center,rotate_unit(axes,choice.shift()));
        if (!detail::finite(offset)) return 0;
        matches[i] = {offset,choice.seat,local ? local->locate(rotate_unit(axes,choice.pin)) : Grip{}};
        if (choice.grid) matches[i].anchor = matches[i].grip.point;
        else if (anchor) matches[i].anchor = local->locate(rotate_unit(axes,anchor->pin)).point;
    }
    std::copy_n(matches.begin(),choices.count,out.begin());
    return choices.count;
}

std::size_t face_matches(std::span<const PoseMember> members, const MountFace& face,
                         FaceAlignment settings, std::span<FaceMatch> out) noexcept {
    return solve_face(members,face,settings,out,true);
}

std::optional<LocalPoint> align_face(std::span<const PoseMember> members, const MountFace& face,
                                     FaceAlignment settings, LocalPoint* matched_seat, Grip* matched_grip) noexcept {
    FaceMatch match;
    if (!solve_face(members,face,settings,{&match,1},matched_grip != nullptr)) return std::nullopt;
    if (matched_grip) *matched_grip = match.grip;
    if (matched_seat) *matched_seat = match.seat;
    return match.offset;
}

// 切平面上离抓点最近的投影，等价于盒内离法线 p+t*n 最近的点。
// 线到盒的距离平方是凸分段二次函数。六个面界定导数过零的区间，区间内直接线性求根。
static LocalPoint ground_pin(LocalPoint p, LocalPoint n, LocalPoint half) noexcept {
    const auto pin = [&](double t) {
        LocalPoint q{};
        for (int i = 0; i < 3; ++i) q[i] = std::clamp(p[i]+t*n[i],-half[i],half[i]);
        return q;
    };
    if (pin(0.) == p) return p;
    const double nn = detail::dot(n,n), depth = detail::dot(n,p), radius = projected_radius(n,half);
    const auto slope = [&](double t) { return t*nn + detail::dot(n,subtract(p,pin(t))); };
    double lo = (-radius-depth)/nn, hi = (radius-depth)/nn;
    for (int i = 0; i < 3; ++i) {
        if (n[i] == 0.) continue;
        for (double side : {-half[i],half[i]}) {
            const double t = (side-p[i])/n[i];
            if (t <= lo || t >= hi) continue;
            const double d = slope(t);
            if (d < 0. || (d == 0. && t < 0.)) lo = t;
            else hi = t;
        }
    }
    const double a = std::max(0.,-slope(lo)), b = std::max(0.,slope(hi));
    return pin(a+b > 0. ? std::lerp(lo,hi,a/(a+b)) : std::clamp(0.,lo,hi));
}

std::optional<GroundGrip> ground_grip(std::span<const PoseMember> members, LocalPoint normal,
                                     double tolerance, LocalRotation rotation,
                                     std::optional<LocalPoint> grip) noexcept {
    if (!unit(normal) || !std::isfinite(tolerance) ||
        tolerance < 0 || (grip && !valid_grip(*grip))) return std::nullopt;
    const auto frame = project_group(members,rotation);
    if (!frame) return std::nullopt;
    const auto middle = frame->position({});
    const auto target = grip ? frame->position(*grip) : middle;
    const auto supports = [&](auto visit) {
        for (std::size_t i = 0; i < members.size(); ++i) {
            const auto& m = members[i];
            const auto axes = quat(m.pose.rotation);
            const auto n = rotate_unit(math::conjugate(axes),normal);
            visit_boxes(m,[&](LocalPoint offset, LocalPoint half) {
                const auto center = add(m.pose.center,offset);
                visit(i,center,half,n,detail::dot(center,normal)-projected_radius(n,half));
            });
        }
    };
    // 容差始终相对于整组最低点，避免随候选切换逐件抬高。
    double bottom = std::numeric_limits<double>::infinity();
    supports([&](std::size_t, LocalPoint, LocalPoint, LocalPoint, double z) { bottom = std::min(bottom,z); });
    if (!std::isfinite(bottom)) return std::nullopt;
    std::size_t base = 0;
    LocalPoint selected{};
    double best_base = std::numeric_limits<double>::infinity(), best = best_base;
    supports([&](std::size_t i, LocalPoint center, LocalPoint half, LocalPoint n, double z) {
        if (z > bottom+tolerance) return;
        const auto& m = members[i];
        const auto project = [&](LocalPoint aim) {
            const auto axes = quat(m.pose.rotation), inverse = math::conjugate(axes);
            const auto p = rotate_unit(inverse,subtract(aim,center));
            return add(center,rotate_unit(axes,ground_pin(p,n,half)));
        };
        // 一次遍历分别选地脚与抓点，跨成员时只改变切向平移。
        const auto anchor = m.regions.empty() ? center : project(middle);
        const auto from_middle = tangent(subtract(anchor,middle),normal);
        const double base_distance = detail::dot(from_middle,from_middle);
        if (base_distance < best_base) {
            best_base = base_distance;
            base = i;
            if (!grip) selected = anchor;
        }
        if (!grip) return;
        const auto point = project(target);
        const auto delta = tangent(subtract(point,target),normal);
        const double distance = detail::dot(delta,delta);
        if (distance < best) {
            best = distance;
            selected = point;
        }
    });
    if (!std::isfinite(best_base) || (grip && !std::isfinite(best))) return std::nullopt;
    return GroundGrip{base,tangent(subtract(selected,members[base].pose.center),normal),frame->locate(selected)};
}

} // namespace gametools::building
