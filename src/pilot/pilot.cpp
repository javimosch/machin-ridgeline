// vacille outside Godot: vac::World on raw Jolt. Behaviour is vacille's core; this file is bodies, joints,
// ground, canopy, and turning ragdoll or clip poses into vertices.
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/PhysicsSettings.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/GroupFilterTable.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/Constraints/SixDOFConstraint.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include "character.h"
#include "skeleton.h"
#include "pilot.h"

using namespace JPH;
using vac::NPART; using vac::NJ;
typedef vac::Vector3 V;
typedef vac::Basis B;
typedef vac::Quaternion Q;
typedef vac::Transform3D T;

namespace {

const float DT = 1.0f / 120, G = 9.81f;
enum { L_GROUND, L_BODY, L_GHOST, L_COUNT };

inline Vec3 j3(const V &v) { return Vec3(v.x, v.y, v.z); }
inline V v3(Vec3Arg v) { return V(v.GetX(), v.GetY(), v.GetZ()); }
inline Quat jq(const Q &q) { return Quat(q.x, q.y, q.z, q.w).Normalized(); }

// ---- vac::World on Jolt
struct JoltWorld : vac::World {
    PhysicsSystem sys;
    TempAllocatorImpl *temp = nullptr;
    JobSystemSingleThreaded *jobs = nullptr;
    BroadPhaseLayerInterfaceTable *bp = nullptr;
    ObjectLayerPairFilterTable *pairs = nullptr;
    ObjectVsBroadPhaseLayerFilterTable *vsbp = nullptr;
    Ref<GroupFilterTable> self = new GroupFilterTable(NPART);
    BodyID body[NPART], ground;
    Ref<SixDOFConstraint> motor[NJ];
    float mass[NPART] = {}, total = 0;

    void start() {
        temp = new TempAllocatorImpl(8 * 1024 * 1024);
        jobs = new JobSystemSingleThreaded(cMaxPhysicsJobs);
        bp = new BroadPhaseLayerInterfaceTable(L_COUNT, L_COUNT);
        pairs = new ObjectLayerPairFilterTable(L_COUNT);
        for (int l = 0; l < L_COUNT; l++) bp->MapObjectToBroadPhaseLayer(l, BroadPhaseLayer((uint8)l));
        pairs->EnableCollision(L_BODY, L_BODY);
        pairs->EnableCollision(L_BODY, L_GROUND);
        vsbp = new ObjectVsBroadPhaseLayerFilterTable(*bp, L_COUNT, *pairs, L_COUNT);
        sys.Init(64, 0, 512, 256, *bp, *vsbp, *pairs);
        PhysicsSettings s = sys.GetPhysicsSettings();
        s.mNumVelocitySteps = 16; s.mNumPositionSteps = 4;   // vacille's project settings
        sys.SetPhysicsSettings(s);
        sys.SetGravity(Vec3(0, -G, 0));
    }
    BodyInterface &bi() { return sys.GetBodyInterface(); }
    const BodyInterface &bi() const { return const_cast<PhysicsSystem &>(sys).GetBodyInterface(); }

    void add_body(const vac::BodySpec &s) override {
        RefConst<Shape> shape;
        if (s.shape == vac::BOX) shape = new BoxShape(j3(s.size) * 0.5f, 0.01f);
        else if (s.shape == vac::CAPSULE) shape = new CapsuleShape(max(0.005f, s.size.y * 0.5f - s.size.x), s.size.x);
        else shape = new SphereShape(s.size.x);
        BodyCreationSettings c(shape, RVec3(j3(s.position)), Quat::sIdentity(), EMotionType::Dynamic, L_BODY);
        c.mOverrideMassProperties = EOverrideMassProperties::MassAndInertiaProvided;
        c.mMassPropertiesOverride.mMass = s.mass;
        c.mMassPropertiesOverride.mInertia = Mat44::sScale(j3(s.inertia));
        c.mFriction = 1.0f; c.mAngularDamping = 0.05f; c.mLinearDamping = 0.0f;
        c.mAllowSleeping = false;
        c.mMotionQuality = EMotionQuality::LinearCast;       // he arrives fast
        c.mCollisionGroup = CollisionGroup(self, 0, s.part);
        body[s.part] = bi().CreateAndAddBody(c, EActivation::Activate);
        mass[s.part] = s.mass; total += s.mass;
    }
    void add_joint(const vac::JointSpec &s) override {
        SixDOFConstraintSettings c;
        c.mSpace = EConstraintSpace::WorldSpace;
        c.mPosition1 = c.mPosition2 = RVec3(j3(s.anchor));
        c.mAxisX1 = c.mAxisX2 = Vec3::sAxisX();
        c.mAxisY1 = c.mAxisY2 = Vec3::sAxisY();
        c.mSwingType = ESwingType::Pyramid;                   // vacille's limits are lopsided
        typedef SixDOFConstraintSettings::EAxis A;
        c.MakeFixedAxis(A::TranslationX); c.MakeFixedAxis(A::TranslationY); c.MakeFixedAxis(A::TranslationZ);
        // vacille's angles are right-handed, as Jolt's are (the Godot adapter negates for Godot, not for Jolt)
        c.SetLimitedAxis(A::RotationX, s.lower.x, s.upper.x);
        c.SetLimitedAxis(A::RotationY, s.lower.y, s.upper.y);
        c.SetLimitedAxis(A::RotationZ, s.lower.z, s.upper.z);
        const BodyLockInterfaceNoLock &locks = sys.GetBodyLockInterfaceNoLock();
        Body *a = locks.TryGetBody(body[s.parent]), *b = locks.TryGetBody(body[s.child]);
        SixDOFConstraint *k = static_cast<SixDOFConstraint *>(c.Create(*a, *b));
        sys.AddConstraint(k);
        motor[s.joint] = k;
    }
    void ignore(int a, int b) override { self->DisableCollision(a, b); }

    T transform(int i) const override {
        RVec3 p; Quat q; bi().GetPositionAndRotation(body[i], p, q);
        return T(B(Q(q.GetX(), q.GetY(), q.GetZ(), q.GetW())), v3(Vec3(p)));
    }
    void set_transform(int i, const T &t) override {
        Q q = t.basis.orthonormalized().get_quaternion();
        bi().SetPositionAndRotation(body[i], RVec3(j3(t.origin)), jq(q), EActivation::Activate);
    }
    V linear_velocity(int i) const override { return v3(bi().GetLinearVelocity(body[i])); }
    V angular_velocity(int i) const override { return v3(bi().GetAngularVelocity(body[i])); }
    void set_linear_velocity(int i, const V &v) override { if (bi().GetMotionType(body[i]) != EMotionType::Static) bi().SetLinearVelocity(body[i], j3(v)); }
    void set_angular_velocity(int i, const V &v) override { bi().SetAngularVelocity(body[i], j3(v)); }
    void impulse(int i, const V &j, const V &off) override { bi().AddImpulse(body[i], j3(j), bi().GetCenterOfMassPosition(body[i]) + j3(off)); }
    void central_impulse(int i, const V &j) override { bi().AddImpulse(body[i], j3(j)); }
    void freeze(int i, bool f) override { bi().SetMotionType(body[i], f ? EMotionType::Kinematic : EMotionType::Dynamic, EActivation::Activate); }
    void present(int i, bool there) override { bi().SetObjectLayer(body[i], there ? L_BODY : L_GHOST); }
    void drive(int n, const Q &target, float k, float c) override {
        typedef SixDOFConstraintSettings::EAxis A;
        SixDOFConstraint *m = motor[n];
        for (A a : { A::RotationX, A::RotationY, A::RotationZ }) {
            SpringSettings &s = m->GetMotorSettings(a).mSpringSettings;
            s.mMode = ESpringMode::StiffnessAndDamping;
            s.mStiffness = max(k, 0.001f); s.mDamping = c;    // 0 stiffness would make Jolt's motor rigid
            m->SetMotorState(a, EMotorState::Position);
        }
        m->SetTargetOrientationCS(jq(target));
    }
    void event(vac::Event, const char *, const V &) override {}

    void set_ground(const float *h, float cx, float cz) {
        if (!ground.IsInvalid()) { bi().RemoveBody(ground); bi().DestroyBody(ground); }
        float half = (PL_PATCH - 1) * (float)PL_CELL * 0.5f;
        HeightFieldShapeSettings s(h, Vec3(cx - half, 0, cz - half), Vec3((float)PL_CELL, 1, (float)PL_CELL), PL_PATCH);
        s.mBlockSize = 2;
        ShapeSettings::ShapeResult r = s.Create();
        if (r.HasError()) { fprintf(stderr, "pilot: ground: %s\n", r.GetError().c_str()); exit(1); }
        BodyCreationSettings c(r.Get(), RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, L_GROUND);
        c.mFriction = 1.0f;
        ground = bi().CreateAndAddBody(c, EActivation::DontActivate);
    }
};

// ---- the skinned mesh and its clips
struct Vert { float p[3], n[3], c[3]; unsigned char j[4]; float w[4]; };
struct Key { V t; Q q; };
struct Clip { std::string name; int frames; float fps; std::vector<Key> keys; };
struct Model {
    std::vector<vac::Bone> bones;
    std::vector<Key> rest;
    std::vector<T> unrest;
    std::vector<Vert> verts;
    std::vector<Clip> clips;

    void load(const char *path) {
        FILE *f = fopen(path, "rb");
        char magic[4]; unsigned head[3];
        auto need = [&](void *p, size_t n) { if (!f || fread(p, 1, n, f) != n) { fprintf(stderr, "pilot: bad %s\n", path); exit(1); } };
        need(magic, 4); need(head, 12);
        std::vector<T> global(head[0]);
        for (unsigned i = 0; i < head[0]; i++) {
            char name[33] = {}; int parent; float v[7];
            need(name, 32); need(&parent, 4); need(v, 28);
            Key k{ V(v[0], v[1], v[2]), Q(v[3], v[4], v[5], v[6]) };
            T local(B(k.q), k.t);
            global[i] = parent < 0 ? local : global[parent] * local;
            rest.push_back(k);
            bones.push_back({ name, parent, global[i] });
            unrest.push_back(global[i].affine_inverse());
        }
        verts.resize(head[1]);
        for (Vert &v : verts) { need(v.p, 36); need(v.j, 4); need(v.w, 16); }
        for (unsigned c = 0; c < head[2]; c++) {
            char name[17] = {}; Clip clip;
            need(name, 16); need(&clip.frames, 4); need(&clip.fps, 4);
            clip.name = name;
            for (int k = 0; k < clip.frames * (int)head[0]; k++) {
                float v[7]; need(v, 28);
                clip.keys.push_back({ V(v[0], v[1], v[2]), Q(v[3], v[4], v[5], v[6]) });
            }
            clips.push_back(clip);
        }
        fclose(f);
    }
    const Clip &clip(const char *name) const {
        for (const Clip &c : clips) if (c.name == name) return c;
        fprintf(stderr, "pilot: no clip %s\n", name); exit(1);
    }
    std::vector<T> pose_rest() const {
        std::vector<T> l;
        for (const Key &k : rest) l.push_back(T(B(k.q), k.t));
        return l;
    }
    std::vector<T> sample(const Clip &c, float time) const {
        float at = CLAMP(time * c.fps, 0.0f, (float)(c.frames - 1));
        int a = (int)at, b = a + 1 < c.frames ? a + 1 : a;
        std::vector<T> l;
        for (size_t i = 0; i < bones.size(); i++) {
            const Key &x = c.keys[a * bones.size() + i], &y = c.keys[b * bones.size() + i];
            l.push_back(T(B(x.q.slerp(y.q, at - a)), x.t.lerp(y.t, at - a)));
        }
        return l;
    }
    std::vector<T> globals(const std::vector<T> &local) const {
        std::vector<T> g(local.size());
        for (size_t i = 0; i < local.size(); i++) g[i] = bones[i].parent < 0 ? local[i] : g[bones[i].parent] * local[i];
        return g;
    }
    int find(const char *name) const {
        for (size_t i = 0; i < bones.size(); i++) if (bones[i].name == name) return (int)i;
        return -1;
    }
};

struct Pilot {
    JoltWorld world;
    vac::Character man;
    vac::Skin skin;
    Model model;
    float ox = 0, oz = 0;            // the physics runs around the ejection point, for single precision
    int phase = PL_NONE;
    float t = 0, open = 0, acc = 0, heading = 0, impact = 0, danger = 0, slope = 0, clip_t = 0, water_t = 0;
    bool pulled = false, touched = false, flaring = false;
    float flare_t = 0;
    int reactions = 0;
    V com, vel, air_vel;
    float heights[PL_PATCH * PL_PATCH], pcx = 0, pcz = 0;
    bool have_ground = false;
    std::vector<T> local, down_local; // the pose drawn, and the one the ragdoll ended in
    T place;                          // where the skeleton sits
    std::vector<float> mesh, lines;

    float h(float x, float z) const {  // ground at a local point, from the patch
        float half = (PL_PATCH - 1) * (float)PL_CELL * 0.5f;
        float fx = CLAMP((x - pcx + half) / (float)PL_CELL, 0.0f, PL_PATCH - 1.001f);
        float fz = CLAMP((z - pcz + half) / (float)PL_CELL, 0.0f, PL_PATCH - 1.001f);
        int i = (int)fx, k = (int)fz; fx -= i; fz -= k;
        const float *p = heights + k * PL_PATCH + i;
        return (p[0] * (1 - fx) + p[1] * fx) * (1 - fz) + (p[PL_PATCH] * (1 - fx) + p[PL_PATCH + 1] * fx) * fz;
    }
    void centre() {
        V c, v; float m = 0;
        for (int i = 0; i < NPART; i++) { c += world.transform(i).origin * world.mass[i]; v += world.linear_velocity(i) * world.mass[i]; m += world.mass[i]; }
        com = c / m; vel = v / m;
    }

    // air and canopy: change of speed shared by every part, the part that holds him up pulled at the chest
    void air(float dt) {
        float M = world.total;
        V wind(2.0f, 0, 1.0f);
        flare_t = flaring && open > 0.9f ? flare_t + dt : MAX(flare_t - dt, 0.0f);
        bool stall = flare_t > 1.5f, slow = flaring && open > 0.9f && !stall;
        V glide = V(sinf(heading), 0, cosf(heading)) * ((slow ? 1.0f : 5.0f) * open);
        V rel = vel - wind - glide;
        float body = M * G / (50.0f * 50.0f);       // 50 m/s tumbling
        float canopy = M * G / (6.0f * 6.0f);       // 6 m/s under a full canopy
        if (slow) canopy *= 4.0f;                    // 3 m/s
        if (stall) canopy *= 0.45f;                  // 9 m/s
        float k = body + (canopy - body) * open * open;
        V f = rel * (-k * rel.length());
        float n = f.length(), most = 5.0f * M * G;
        if (n > most) { f = f * (most / n); n = most; }
        if (n < 1e-3f) return;
        float hung = open > 0 ? MIN(n, 1.3f * M * G) : 0;
        V up = f * (hung / n);
        world.central_impulse(vac::CHEST, up * dt);
        V rest_ = f - up;
        for (int i = 0; i < NPART; i++) world.central_impulse(i, rest_ * (dt * world.mass[i] / M));
    }

    void hurt(float dmg) {
        if (dmg <= 0) return;
        man.damage(MIN(dmg, 100.0f));
        // a hard arrival takes the legs first
        float lame = CLAMP(dmg / 80.0f, 0.0f, 0.9f);
        man.hit(vac::SHIN_L, V(), V(), lame, 0, lame * 0.6f, 1);
        man.hit(vac::SHIN_R, V(), V(), lame * 0.7f, 0, lame * 0.3f, 1);
    }

    void tick() {
        t += DT;
        if (phase == PL_RISE || phase == PL_UP) { rise(); return; }
        centre();
        float floor_y = h(world.transform(vac::PELVIS).origin.x, world.transform(vac::PELVIS).origin.z);
        bool wet = floor_y < 0;
        man.set_ground_height(MAX(floor_y, 0.0f));   // the core knows one flat floor: give it the one under him
        float low = 1e9f;
        for (int i = 0; i < NPART; i++) { V p = world.transform(i).origin; low = MIN(low, p.y - MAX(h(p.x, p.z), 0.0f)); }

        if (!touched) {
            if (!pulled && t > 1.5f) pulled = true;
            if (pulled && t > 0.6f) open = MIN(1.0f, open + DT / 1.6f);
            if (open > 0.3f) phase = PL_CHUTE;
        } else open = MAX(0.0f, open - DT / 0.5f);       // released on arrival

        // what is coming: where he lands at this speed, how fast, on what
        float agl = MAX(com.y - MAX(floor_y, 0.0f), 0.0f);
        float sink = MAX(-vel.y, 0.5f), eta = MIN(agl / sink, 6.0f);
        V spot(com.x + vel.x * eta, 0, com.z + vel.z * eta);
        spot.y = MAX(h(spot.x, spot.z), 0.0f);
        float gx = (h(spot.x + 3, spot.z) - h(spot.x - 3, spot.z)) / 6, gz = (h(spot.x, spot.z + 3) - h(spot.x, spot.z - 3)) / 6;
        slope = sqrtf(gx * gx + gz * gz);
        bool sea = h(spot.x, spot.z) < 0;
        float speed = vel.length();
        danger = 0;
        if (!touched && agl < 60) {
            float fast = CLAMP((speed - 7.0f) / 12.0f, 0.0f, 1.0f), steep = CLAMP((slope - 0.35f) / 0.6f, 0.0f, 1.0f);
            danger = CLAMP(fast + steep + (sea ? 0.6f : 0.0f), 0.0f, 1.0f) * CLAMP(1.6f - agl / 40.0f, 0.0f, 1.0f);
            if (danger > 0.05f) man.danger(spot, danger);
        }

        if (!touched && low < 0.22f && t > 0.5f) {
            touched = true;
            impact = MAX(air_vel.length(), speed);
            if (wet) { phase = PL_WATER; hurt(MAX(0.0f, impact - 9) * 8); }
            else {
                phase = PL_DOWN;
                float dmg = MAX(0.0f, impact - 8.0f) * 7.0f + MAX(0.0f, slope - 0.5f) * 30.0f;
                hurt(dmg);
                if (impact > 13 && man.status().health > 0) man.limp(3.0f);
            }
        }
        air_vel = vel;

        if (phase != PL_DEAD) air(DT);
        if (wet) {
            for (int i = 0; i < NPART; i++) {
                float deep = -world.transform(i).origin.y;
                if (deep <= 0) continue;
                V v = world.linear_velocity(i);
                float lift = G * (i == vac::CHEST || i == vac::HEAD || i == vac::ABDOMEN ? 1.9f : 1.0f) * CLAMP(deep * 3, 0.0f, 1.0f);
                world.central_impulse(i, (V(0, lift, 0) - v * 4.0f) * (world.mass[i] * DT));
            }
        }
        man.tick(DT);
        world.sys.Update(DT, 1, world.temp, world.jobs);

        vac::Status s = man.status();
        const char *names[] = { "watch", "guard", "cower", "flee", "curl" };
        for (int i = 0; i < 5; i++) if (s.reaction && !strcmp(s.reaction, names[i])) reactions |= 1 << i;
        if (s.dead) phase = PL_DEAD;
        draw_ragdoll();
        // badly hurt, he stays where he is: elan's get-up is for legs that work
        if (phase == PL_DOWN && s.ready_to_rise && !s.out && s.health >= 50) begin_rise(s);
    }

    void draw_ragdoll() {
        T parts[NPART];
        for (int i = 0; i < NPART; i++) parts[i] = world.transform(i);
        skin.hold(parts);
        local = model.pose_rest();
        place = T();
        skin.apply(1.0f, place, local);
        if (open > 0) {  // hands on the risers: elan's clip over vacille's arms, relative to the chest
            std::vector<T> hang = model.sample(model.clip("chute"), 99);
            for (const char *n : { "LeftShoulder", "LeftUpperArm", "LeftLowerArm", "RightShoulder", "RightUpperArm", "RightLowerArm" }) {
                int b = model.find(n);
                if (b >= 0) local[b].basis = B(local[b].basis.get_quaternion().slerp(hang[b].basis.get_quaternion(), open));
            }
        }
    }

    // vacille has settled: hand him to elan's get-up, from the pose he lies in
    void begin_rise(const vac::Status &s) {
        float yaw = s.rise_yaw + (float)Math_PI;   // vacille faces -Z, the clips +Z
        B turn(V(0, 1, 0), yaw);
        const Clip &c = model.clip(s.prone ? "front" : "back");
        V hips = model.sample(c, 0)[0].origin, at = world.transform(vac::PELVIS).origin;
        V off = turn.xform(V(hips.x, 0, hips.z));
        T here(turn, V(at.x - off.x, MAX(h(at.x, at.z), 0.0f), at.z - off.z));
        T parts[NPART];
        for (int i = 0; i < NPART; i++) parts[i] = world.transform(i);
        skin.hold(parts);
        down_local = model.pose_rest();
        skin.apply(1.0f, here, down_local);
        place = here;
        man.release();
        phase = PL_RISE; clip_t = 0;
        rise_name = s.prone ? "front" : "back";
    }
    const char *rise_name = "back";
    void rise() {
        clip_t += DT;
        const Clip &c = model.clip(phase == PL_RISE ? rise_name : "wave");
        std::vector<T> want = model.sample(c, clip_t);
        if (phase == PL_RISE && clip_t < 0.6f) {
            float w = clip_t / 0.6f;
            for (size_t i = 0; i < want.size(); i++)
                want[i] = T(B(down_local[i].basis.get_quaternion().slerp(want[i].basis.get_quaternion(), w)), down_local[i].origin.lerp(want[i].origin, w));
        }
        local = want;
        if (phase == PL_RISE && clip_t > (c.frames - 1) / c.fps + 0.2f) { phase = PL_UP; clip_t = 0; }
        V hips = place.xform(local[0].origin);
        com = hips; vel = V(); danger = 0;
    }

    void vertex(V p, V n, const float *c) {
        const float v[9] = { p.x, p.y, p.z, n.x, n.y, n.z, c[0], c[1], c[2] };
        mesh.insert(mesh.end(), v, v + 9);
    }
    void build_mesh() {
        mesh.clear(); lines.clear();
        if (phase == PL_NONE || local.empty()) return;
        std::vector<T> g = model.globals(local);
        for (size_t i = 0; i < g.size(); i++) g[i] = place * g[i] * model.unrest[i];
        for (const Vert &v : model.verts) {
            V p, n, at(v.p[0], v.p[1], v.p[2]), nor(v.n[0], v.n[1], v.n[2]);
            for (int k = 0; k < 4; k++) if (v.w[k] > 0) {
                p += g[v.j[k]].xform(at) * v.w[k];
                n += g[v.j[k]].basis.xform(nor) * v.w[k];
            }
            vertex(p, n.normalized(), v.c);
        }
        if (open > 0.02f && (phase == PL_FALL || phase == PL_CHUTE || phase == PL_DOWN)) canopy();
    }
    // a ram-air canopy: an arched strip of panels, trailing his velocity
    void canopy() {
        V chest = world.transform(vac::CHEST).origin;
        V lag = vel * -0.04f;
        V up = (V(0, 1, 0) + lag).normalized();
        V fwd(sinf(heading), 0, cosf(heading));
        V side = up.cross(fwd).normalized(); fwd = side.cross(up);
        V top = chest + up * (5.0f * (0.35f + 0.65f * open));
        const int N = 10;
        auto at = [&](int i, int e) {
            float u = (float)i / N * 2 - 1, span = 3.4f * open + 0.3f;
            return top + side * (u * span) + up * (-1.2f * u * u * open) + fwd * (e ? -0.9f : 0.9f) * (0.4f + 0.6f * open);
        };
        const float red[3] = { 0.55f, 0.04f, 0.02f }, white[3] = { 0.75f, 0.74f, 0.68f };
        for (int i = 0; i < N; i++) {
            V a = at(i, 0), b = at(i + 1, 0), c = at(i, 1), d = at(i + 1, 1);
            V n = (b - a).cross(c - a).normalized();
            if (n.dot(up) < 0) n = -n;
            const float *col = i & 1 ? white : red;
            for (V p : { a, b, c, b, d, c }) vertex(p, n, col);
            for (V p : { a, c, b, b, c, d }) vertex(p + up * -0.02f, -n, col);
        }
        for (int i = 0; i <= N; i += 2) for (int e = 0; e < 2; e++) {
            V hand = chest + side * (i < N / 2 ? -0.18f : i > N / 2 ? 0.18f : 0.0f) + up * 0.25f, tip = at(i, e);
            const float l[6] = { hand.x, hand.y, hand.z, tip.x, tip.y, tip.z };
            lines.insert(lines.end(), l, l + 6);
        }
    }
};

Pilot *P = nullptr;

}  // namespace

extern "C" {

void pl_init(const char *path) {
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory();
    RegisterTypes();
    P = new Pilot();
    P->model.load(path);
    std::vector<std::string> missing = P->skin.setup(P->model.bones, B(), nullptr, true);
    if (!missing.empty()) { fprintf(stderr, "pilot: vacille finds no bone for %s\n", missing[0].c_str()); exit(1); }
    P->world.start();
    P->man.rig = P->skin.rig;               // the ragdoll takes the model's proportions
    P->man.gaits = false; P->man.flees = false; P->man.getup = false; P->man.tidy = false;
    P->man.persist = false; P->man.start_active = false;
    P->man.set_ground_height(0);
    P->man.create(&P->world, V(0, 0, 0));
}
void pl_reset(void) {
    Pilot &p = *P;
    if (p.phase == PL_NONE) return;
    p.man.release(); p.man.revive(); p.man.release();
    p.phase = PL_NONE; p.have_ground = false;
}
void pl_eject(double px, double py, double pz, double fx, double fy, double fz, double ux, double uy, double uz,
              double vx, double vy, double vz) {
    Pilot &p = *P;
    pl_reset();
    p.ox = (float)px; p.oz = (float)pz;
    V f = V(fx, fy, fz).normalized(), u = V(ux, uy, uz).normalized();
    B face(u.cross(f), u, f);                // model axes: +X its left, +Y up, +Z ahead
    face = face.orthonormalized();
    std::vector<T> seat = p.model.sample(p.model.clip("chute"), 99);
    std::vector<T> g = p.model.globals(seat);
    T posed[NPART], out[NPART];
    for (int i = 0; i < NPART; i++) posed[i] = g[p.skin.bone[i]];
    T sk(face, V());
    sk.origin = V(0, (float)py, 0) + u * 1.2f - sk.xform(posed[vac::PELVIS].origin);
    p.skin.pose(sk, posed, out);
    V kick = V(vx, vy, vz) + u * 18.0f;      // the seat's rockets
    p.man.revive();
    p.man.set_ground_height(0);
    p.man.take_over(out, out[vac::PELVIS].origin, atan2f(-f.x, -f.z), kick, face.xform(V(-1.2f, 0, 0.4f)));
    p.phase = PL_FALL; p.t = 0; p.open = 0; p.acc = 0; p.impact = 0; p.danger = 0; p.slope = 0;
    p.pulled = false; p.touched = false; p.flaring = false; p.flare_t = 0; p.reactions = 0; p.have_ground = false;
    p.heading = atan2f(f.x, f.z);
    p.com = out[vac::CHEST].origin; p.vel = kick; p.air_vel = kick;
    p.draw_ragdoll();
}
int pl_patch_wanted(void) {
    if (P->phase == PL_NONE || P->phase >= PL_RISE) return 0;
    if (P->have_ground && fabsf(P->com.x - P->pcx) < 45 && fabsf(P->com.z - P->pcz) < 45) return 0;
    P->pcx = P->com.x; P->pcz = P->com.z;
    return 1;
}
double pl_patch_cx(void) { return P->pcx + P->ox; }
double pl_patch_cz(void) { return P->pcz + P->oz; }
void pl_patch_height(int k, double h) { if (k >= 0 && k < PL_PATCH * PL_PATCH) P->heights[k] = (float)h; }
void pl_patch_apply(void) { P->world.set_ground(P->heights, P->pcx, P->pcz); P->have_ground = true; }
void pl_step(double dt, double turn, int open, int flare) {
    Pilot &p = *P;
    if (p.phase == PL_NONE || !p.have_ground) return;
    if (open) p.pulled = true;
    p.flaring = flare != 0;
    p.acc += MIN((float)dt, 0.1f);
    while (p.acc >= DT) {
        p.acc -= DT;
        p.heading -= (float)turn * 0.9f * DT;
        p.tick();
    }
}
int pl_phase(void) { return P->phase; }
double pl_x(void) { return P->com.x + P->ox; }
double pl_y(void) { return P->com.y; }
double pl_z(void) { return P->com.z + P->oz; }
double pl_heading(void) { return P->heading; }
double pl_agl(void) { return P->have_ground ? MAX(P->com.y - MAX(P->h(P->com.x, P->com.z), 0.0f), 0.0f) : 0; }
double pl_vspeed(void) { return P->vel.y; }
double pl_speed(void) { return P->vel.length(); }
double pl_health(void) { return P->man.status().health; }
double pl_impact(void) { return P->impact; }
double pl_danger(void) { return P->danger; }
double pl_slope(void) { return P->slope; }
double pl_fear(void) { return P->man.status().fear; }
const char *pl_reaction(void) { const char *r = P->man.status().reaction; return r ? r : ""; }
int pl_reactions(void) { return P->reactions; }
const float *pl_mesh(int *vertices) { P->build_mesh(); *vertices = (int)P->mesh.size() / 9; return P->mesh.data(); }
const float *pl_lines(int *segments) { *segments = (int)P->lines.size() / 6; return P->lines.data(); }
double pl_ox(void) { return P->ox; }
double pl_oz(void) { return P->oz; }
}
