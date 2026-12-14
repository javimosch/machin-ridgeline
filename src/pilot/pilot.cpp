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
    // under the canopy and on foot he is posed from clips; vacille has him while he falls and lands hard
    bool ragdoll = false;
    float t = 0, open = 0, acc = 0, heading = 0, impact = 0, danger = 0, slope = 0, clip_t = 0, gait = 0;
    float turn = 0, walk = 0, bank = 0, swing = 0, swing_v = 0, moving = 0;
    bool pulled = false, touched = false, bracing = false;
    float brace_t = 0, blend = 0, blend_len = 0.6f;
    int reactions = 0;
    V com, vel, air_vel;
    float heights[PL_PATCH * PL_PATCH], pcx = 0, pcz = 0;
    bool have_ground = false;
    std::vector<T> local, from;       // the pose drawn, and the one being blended out
    T place, from_place;              // where the skeleton sits
    std::vector<float> mesh, lines;
    const char *rise_name = "back";

    float h(float x, float z) const {  // ground at a local point, from the patch
        float half = (PL_PATCH - 1) * (float)PL_CELL * 0.5f;
        float fx = CLAMP((x - pcx + half) / (float)PL_CELL, 0.0f, PL_PATCH - 1.001f);
        float fz = CLAMP((z - pcz + half) / (float)PL_CELL, 0.0f, PL_PATCH - 1.001f);
        int i = (int)fx, k = (int)fz; fx -= i; fz -= k;
        const float *p = heights + k * PL_PATCH + i;
        return (p[0] * (1 - fx) + p[1] * fx) * (1 - fz) + (p[PL_PATCH] * (1 - fx) + p[PL_PATCH + 1] * fx) * fz;
    }
    float steepness(float x, float z) const {
        float gx = (h(x + 3, z) - h(x - 3, z)) / 6, gz = (h(x, z + 3) - h(x, z - 3)) / 6;
        return sqrtf(gx * gx + gz * gz);
    }
    V ahead() const { return V(sinf(heading), 0, cosf(heading)); }
    void centre() {
        V c, v; float m = 0;
        for (int i = 0; i < NPART; i++) { c += world.transform(i).origin * world.mass[i]; v += world.linear_velocity(i) * world.mass[i]; m += world.mass[i]; }
        com = c / m; vel = v / m;
    }

    // change of speed per second from air and canopy, for the whole of him
    V drag(float dt) {
        V wind(1.6f, 0, 0.8f);
        brace_t = bracing && open > 0.9f ? brace_t + dt : MAX(brace_t - dt, 0.0f);
        bool slow = bracing && open > 0.9f && brace_t < 1.5f;
        V glide = ahead() * (1.5f * open);        // a round canopy slips a little, no more
        V rel = vel - wind * (slow ? 0.3f : 1.0f) - (slow ? V() : glide);
        float body = G / (50.0f * 50.0f);         // 50 m/s tumbling
        float canopy = G / (6.0f * 6.0f);         // 6 m/s under silk
        if (slow) canopy *= 3.2f;                 // 3.4 m/s
        float k = body + (canopy - body) * open * open;
        V f = rel * (-k * rel.length());
        float n = f.length(), most = 5.0f * G;
        return n > most ? f * (most / n) : f;
    }

    // what is coming: where he lands at this speed, how fast, on what
    void look_ahead() {
        float floor_y = MAX(h(com.x, com.z), 0.0f);
        float agl = MAX(com.y - floor_y, 0.0f), eta = MIN(agl / MAX(-vel.y, 0.5f), 6.0f);
        V spot(com.x + vel.x * eta, 0, com.z + vel.z * eta);
        spot.y = MAX(h(spot.x, spot.z), 0.0f);
        slope = steepness(spot.x, spot.z);
        danger = 0;
        if (!touched && agl < 60 && h(spot.x, spot.z) >= 0) {
            float fast = CLAMP((vel.length() - 5.0f) / 10.0f, 0.0f, 1.0f), steep = CLAMP((slope - 0.35f) / 0.6f, 0.0f, 1.0f);
            danger = CLAMP(fast + steep, 0.0f, 1.0f) * CLAMP(1.6f - agl / 40.0f, 0.0f, 1.0f);
            if (ragdoll && danger > 0.05f) man.danger(spot, danger);
        }
    }

    void hurt(float dmg) {
        if (dmg <= 0) return;
        man.damage(MIN(dmg, 100.0f));
        float lame = CLAMP(dmg / 80.0f, 0.0f, 0.9f);   // a hard arrival takes the legs first
        man.hit(vac::SHIN_L, V(), V(), lame, 0, lame * 0.6f, 1);
        man.hit(vac::SHIN_R, V(), V(), lame * 0.7f, 0, lame * 0.3f, 1);
    }
    float health() const { return man.status().health; }

    void start_blend(float seconds) { from = local; from_place = place; blend = 0; blend_len = seconds; }
    // cross from the pose drawn before into `want`, both measured in the world
    void settle(const std::vector<T> &want, const T &where) {
        blend = MIN(blend + DT, blend_len);
        float w = blend_len > 0 ? blend / blend_len : 1;
        if (w >= 1 || from.size() != want.size()) { local = want; place = where; return; }
        std::vector<T> out = want;
        for (size_t i = 0; i < out.size(); i++) {
            T a = from[i], b = want[i];
            if (model.bones[i].parent < 0) { a = from_place * a; b = where * b; }
            out[i] = T(B(a.basis.get_quaternion().slerp(b.basis.get_quaternion(), w)), a.origin.lerp(b.origin, w));
        }
        for (size_t i = 0; i < out.size(); i++)
            if (model.bones[i].parent < 0) out[i] = where.affine_inverse() * out[i];
        local = out; place = where;
    }
    // where the skeleton goes so that the pose's pelvis is at `pelvis`, turned by `basis`
    T seat(const std::vector<T> &pose, const B &basis, const V &pelvis) {
        T where(basis, V());
        V hips = model.globals(pose)[skin.bone[vac::PELVIS]].origin;
        where.origin = pelvis - basis.xform(hips);
        return where;
    }

    // vacille takes him, as the game has him now
    void go_ragdoll(const V &velocity, const V &spin) {
        std::vector<T> g = model.globals(local);
        T posed[NPART], out[NPART];
        for (int i = 0; i < NPART; i++) posed[i] = g[skin.bone[i]];
        skin.pose(place, posed, out);
        man.set_ground_height(MAX(h(com.x, com.z), 0.0f));
        man.take_over(out, out[vac::PELVIS].origin, atan2f(-sinf(heading), -cosf(heading)), velocity, spin);
        ragdoll = true;
    }

    void fall_tick() {
        centre();
        float floor_y = h(world.transform(vac::PELVIS).origin.x, world.transform(vac::PELVIS).origin.z);
        man.set_ground_height(MAX(floor_y, 0.0f));   // the core knows one flat floor: give it the one under him
        float low = 1e9f;
        for (int i = 0; i < NPART; i++) { V p = world.transform(i).origin; low = MIN(low, p.y - MAX(h(p.x, p.z), 0.0f)); }
        look_ahead();
        V d = drag(DT);
        if (!touched) {
            if (!pulled && t > 1.5f) pulled = true;
            if (pulled && t > 0.6f) open = MIN(1.0f, open + DT / 1.6f);
        } else open = MAX(0.0f, open - DT / 0.5f);       // released on arrival

        if (!touched && low < 0.22f && t > 0.5f) {
            touched = true;
            impact = MAX(air_vel.length(), vel.length());
            if (floor_y < 0) { if (health() > 0) hurt(MAX(0.0f, impact - 12) * 6); swim(); return; }
            phase = PL_DOWN;
            hurt(MAX(0.0f, impact - 7.5f) * 7.0f + MAX(0.0f, slope - 0.5f) * 30.0f);
            if (impact > 13 && health() > 0) man.limp(3.0f);
        }
        air_vel = vel;
        for (int i = 0; i < NPART; i++) world.central_impulse(i, d * (DT * world.mass[i]));
        man.tick(DT);
        world.sys.Update(DT, 1, world.temp, world.jobs);

        vac::Status s = man.status();
        const char *names[] = { "watch", "guard", "cower", "flee", "curl" };
        for (int i = 0; i < 5; i++) if (s.reaction && !strcmp(s.reaction, names[i])) reactions |= 1 << i;
        if (s.dead) phase = PL_DEAD;
        draw_ragdoll();
        // the silk is full: from here he hangs from it
        if (!touched && open > 0.35f && !s.dead && com.y - MAX(floor_y, 0.0f) > 6.0f) {
            start_blend(0.9f);
            man.release(); ragdoll = false; phase = PL_CHUTE;
            swing = CLAMP(vel.dot(ahead()) * 0.03f, -0.7f, 0.7f); swing_v = 0;
        }
        if (phase == PL_DOWN && s.ready_to_rise && !s.out && s.health >= 25) begin_rise(s);
    }

    void canopy_tick() {
        heading -= turn * 0.7f * DT;
        bank += (turn * 0.18f - bank) * DT * 2.0f;
        swing_v += (-swing * 6.0f - swing_v * 0.9f) * DT;  swing += swing_v * DT;
        pulled = true; open = MIN(1.0f, open + DT / 1.6f);
        vel += (drag(DT) + V(0, -G, 0)) * DT;
        com += vel * DT;
        look_ahead();
        std::vector<T> hang = model.sample(model.clip("chute"), 99);
        B face = B(V(0, 1, 0), heading) * B(V(1, 0, 0), swing) * B(V(0, 0, 1), bank);
        settle(hang, seat(hang, face, com));
        float feet = com.y - 0.95f, floor_y = h(com.x, com.z);
        float speed = vel.length();
        bool gentle = speed <= 5.0f && steepness(com.x, com.z) < 0.4f;
        if (floor_y < 0) {
            if (feet <= 0) { touched = true; impact = speed; swim(); }
        } else if (gentle && feet - floor_y <= 0.05f) {      // on his feet
            touched = true; impact = speed; phase = PL_UP; open = 0;
            com.y = floor_y; vel = V(); start_blend(0.5f);
        } else if (!gentle && feet - floor_y <= 0.5f) {      // vacille's to deal with
            V v = vel;
            go_ragdoll(v, B(V(0, 1, 0), heading).xform(V(1.0f, 0, 0)));
            phase = PL_FALL; air_vel = v; centre();
        }
    }

    void swim() {
        if (ragdoll) { start_blend(0.8f); man.release(); ragdoll = false; }
        else start_blend(0.8f);
        phase = health() > 0 ? PL_WATER : PL_DEAD; open = 0; danger = 0;
        com.y = 0; vel = V(); clip_t = 0;
    }

    // the dinghy: paddled, bobbing; he steps out when it grounds
    void water_tick() {
        clip_t += DT;
        heading -= turn * 0.8f * DT;
        float push = CLAMP(walk, -1.0f, 2.0f);
        V step = ahead() * (push * 1.4f * DT) + V(0.12f, 0, 0.06f) * DT;
        com.x += step.x; com.z += step.z;
        com.y = 0.04f * sinf(clip_t * 1.9f);
        std::vector<T> sit = model.sample(model.clip("sit"), 99);
        for (const char *n : { "LeftUpperArm", "RightUpperArm" }) {   // paddling with his hands
            int b = model.find(n);
            float a = sinf(clip_t * 5.0f + (n[0] == 'L' ? 0.0f : 3.14f)) * 0.5f * MIN(fabsf(push), 1.0f);
            if (b >= 0) sit[b].basis = B(V(1, 0, 0), a) * sit[b].basis;
        }
        settle(sit, seat(sit, B(V(0, 1, 0), heading), V(com.x, com.y + 0.24f, com.z)));
        float floor_y = h(com.x, com.z);
        if (floor_y > -0.3f) { phase = PL_UP; com.y = MAX(floor_y, 0.0f); start_blend(0.7f); }
    }

    // on foot: the walk cycle is advanced by the ground covered, so the feet do not skate
    void foot_tick() {
        const Clip &c = model.clip("walk");
        float len = (c.frames - 1) / c.fps;
        V a = c.keys[0].t, b = c.keys[(c.frames - 1) * model.bones.size()].t;
        float stride = MAX((V(b.x, 0, b.z) - V(a.x, 0, a.z)).length(), 0.1f);
        heading -= turn * 2.2f * DT;
        float lame = health() < 60 ? 0.55f : 1.0f;
        float want = (walk < 0 ? walk * 0.8f : walk > 1 ? 3.6f : walk * 1.5f) * lame;
        moving += CLAMP(want - moving, -6.0f * DT, 6.0f * DT);
        V next = V(com.x, 0, com.z) + ahead() * (moving * DT);
        float here = h(com.x, com.z), there = h(next.x, next.z);
        if (there - here < 0.9f * fabsf(moving) * DT + 0.001f) { com.x = next.x; com.z = next.z; }   // too steep to climb
        else moving = 0;
        float floor_y = h(com.x, com.z);
        if (floor_y < -0.6f) { swim(); return; }
        com.y = MAX(floor_y, 0.0f); vel = ahead() * moving; danger = 0; slope = steepness(com.x, com.z);
        gait += moving * DT / stride * len;
        gait = fmodf(gait + len * 8, len);
        std::vector<T> step = model.sample(c, gait);
        for (size_t i = 0; i < step.size(); i++)             // the clip travels; here the game does
            if (model.bones[i].parent < 0) { step[i].origin.x = 0; step[i].origin.z = 0; }
        std::vector<T> stand = model.sample(model.clip("wave"), 99);
        float w = CLAMP(fabsf(moving) / 1.2f, 0.0f, 1.0f);
        for (size_t i = 0; i < step.size(); i++) {
            V o = step[i].origin;
            if (model.bones[i].parent < 0) o = V(0, vac::Math::lerp(stand[i].origin.y, step[i].origin.y, w), 0);
            step[i] = T(B(stand[i].basis.get_quaternion().slerp(step[i].basis.get_quaternion(), w)), o);
        }
        settle(step, T(B(V(0, 1, 0), heading), V(com.x, com.y, com.z)));
    }

    void tick() {
        t += DT;
        if (ragdoll) fall_tick();
        else if (phase == PL_CHUTE) canopy_tick();
        else if (phase == PL_WATER) water_tick();
        else if (phase == PL_UP) foot_tick();
        else if (phase == PL_RISE) rise_tick();
    }

    void draw_ragdoll() {
        T parts[NPART];
        for (int i = 0; i < NPART; i++) parts[i] = world.transform(i);
        skin.hold(parts);
        std::vector<T> want = model.pose_rest();
        skin.apply(1.0f, T(), want);
        settle(want, T());
    }

    // vacille has settled: hand him to elan's get-up, from the pose he lies in
    void begin_rise(const vac::Status &s) {
        B face(V(0, 1, 0), s.rise_yaw + (float)Math_PI);   // vacille faces -Z, the clips +Z
        heading = s.rise_yaw + (float)Math_PI;
        const Clip &c = model.clip(s.prone ? "front" : "back");
        V hips = model.sample(c, 0)[0].origin, at = world.transform(vac::PELVIS).origin;
        V off = face.xform(V(hips.x, 0, hips.z));
        T here(face, V(at.x - off.x, MAX(h(at.x, at.z), 0.0f), at.z - off.z));
        T parts[NPART];
        for (int i = 0; i < NPART; i++) parts[i] = world.transform(i);
        skin.hold(parts);
        std::vector<T> down = model.pose_rest();
        skin.apply(1.0f, here, down);
        local = down; place = here; start_blend(0.6f);
        man.release(); ragdoll = false;
        phase = PL_RISE; clip_t = 0;
        rise_name = s.prone ? "front" : "back";
    }
    void rise_tick() {
        clip_t += DT;
        const Clip &c = model.clip(rise_name);
        std::vector<T> want = model.sample(c, clip_t);
        T here = place;
        settle(want, here);
        V hips = here.xform(want[0].origin);
        com = V(hips.x, MAX(h(hips.x, hips.z), 0.0f), hips.z); vel = V(); danger = 0;
        if (clip_t > (c.frames - 1) / c.fps + 0.2f) { phase = PL_UP; moving = 0; start_blend(0.4f); }
    }

    void vertex(V p, V n, const float *c) {
        const float v[9] = { p.x, p.y, p.z, n.x, n.y, n.z, c[0], c[1], c[2] };
        mesh.insert(mesh.end(), v, v + 9);
    }
    void line(V a, V b) { const float l[6] = { a.x, a.y, a.z, b.x, b.y, b.z }; lines.insert(lines.end(), l, l + 6); }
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
        if (phase == PL_WATER) dinghy();
    }
    // a round silk canopy, trailing his velocity
    void canopy() {
        V chest = com + V(0, 0.3f, 0);
        V up = (V(0, 1, 0) + vel * -0.04f).normalized();
        V side = up.cross(ahead()).normalized(), fwd = side.cross(up);
        V top = chest + up * (6.5f * (0.4f + 0.6f * open));
        const int N = 16, R = 4;
        float radius = 0.4f + 3.2f * open;
        auto at = [&](int i, int r) {
            float a = (float)i / N * (float)Math_TAU, e = (float)r / R * 1.25f;
            float gore = r == R ? (i % 2 ? 0.0f : -0.18f) : 0.0f;          // scalloped hem
            return top + (side * cosf(a) + fwd * sinf(a)) * (radius * sinf(e)) + up * (radius * 0.75f * (cosf(e) - 0.3f) + gore);
        };
        const float silk[3] = { 1.02f, 0.90f, 0.66f }, shade[3] = { 1.01f, 0.72f, 0.50f };   // over 1: lit through, not shaded
        for (int i = 0; i < N; i++) for (int r = 0; r < R; r++) {
            V a = at(i, r), b = at(i + 1, r), c = at(i, r + 1), d = at(i + 1, r + 1);
            V n = (c - a).cross(d - b).normalized();
            if (n.dot((a + d) * 0.5f - (top - up * radius)) < 0) n = -n;
            const float *col = i & 1 ? silk : shade;
            for (V p : { a, b, c, b, d, c }) vertex(p, n, col);
        }
        for (int i = 0; i < N; i += 2) line(chest + side * (cosf((float)i / N * (float)Math_TAU) * 0.2f), at(i, R));
    }
    // a one-man rubber dinghy
    void dinghy() {
        V mid(com.x, com.y + 0.12f, com.z), f = ahead(), s(f.z, 0, -f.x);
        const float yellow[3] = { 0.85f, 0.55f, 0.02f }, floor_c[3] = { 0.20f, 0.16f, 0.05f };
        const int N = 20, K = 8;
        auto at = [&](int i, int k, V &n) {
            float a = (float)i / N * (float)Math_TAU, b = (float)k / K * (float)Math_TAU;
            V out = f * cosf(a) + s * sinf(a);
            n = out * cosf(b) + V(0, sinf(b), 0);
            return mid + f * (cosf(a) * 0.95f) + s * (sinf(a) * 0.62f) + n * 0.2f;
        };
        for (int i = 0; i < N; i++) {
            for (int k = 0; k < K; k++) {
                V na, nb, nc, nd, a = at(i, k, na), b = at(i + 1, k, nb), c = at(i, k + 1, nc), d = at(i + 1, k + 1, nd);
                vertex(a, na, yellow); vertex(b, nb, yellow); vertex(c, nc, yellow);
                vertex(b, nb, yellow); vertex(d, nd, yellow); vertex(c, nc, yellow);
            }
            V n, a = at(i, K / 2, n), b = at(i + 1, K / 2, n);
            vertex(V(mid.x, mid.y - 0.05f, mid.z), V(0, 1, 0), floor_c); vertex(a, V(0, 1, 0), floor_c); vertex(b, V(0, 1, 0), floor_c);
        }
    }
};

Pilot *P = nullptr;

}  // namespace

extern "C" {

int pl_available(void) { return 1; }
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
    p.phase = PL_NONE; p.have_ground = false; p.ragdoll = false;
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
    V kick = V(vx, vy, vz) * 0.8f + u * 7.0f;   // over the side
    p.man.revive();
    p.man.set_ground_height(0);
    p.man.take_over(out, out[vac::PELVIS].origin, atan2f(-f.x, -f.z), kick, face.xform(V(-1.2f, 0, 0.4f)));
    p.phase = PL_FALL; p.t = 0; p.open = 0; p.acc = 0; p.impact = 0; p.danger = 0; p.slope = 0;
    p.pulled = false; p.touched = false; p.bracing = false; p.brace_t = 0; p.ragdoll = true;
    p.moving = 0; p.gait = 0; p.turn = 0; p.walk = 0; p.bank = 0; p.reactions = 0; p.have_ground = false;
    p.heading = atan2f(f.x, f.z);
    p.com = out[vac::CHEST].origin; p.vel = kick; p.air_vel = kick;
    p.blend = p.blend_len = 0; p.draw_ragdoll();
}
int pl_patch_wanted(void) {
    if (P->phase == PL_NONE) return 0;
    if (P->have_ground && fabsf(P->com.x - P->pcx) < 45 && fabsf(P->com.z - P->pcz) < 45) return 0;
    P->pcx = P->com.x; P->pcz = P->com.z;
    return 1;
}
double pl_patch_cx(void) { return P->pcx + P->ox; }
double pl_patch_cz(void) { return P->pcz + P->oz; }
void pl_patch_height(int k, double h) { if (k >= 0 && k < PL_PATCH * PL_PATCH) P->heights[k] = (float)h; }
void pl_patch_apply(void) { P->world.set_ground(P->heights, P->pcx, P->pcz); P->have_ground = true; }
void pl_step(double dt, double turn, int open, int brace, double walk) {
    Pilot &p = *P;
    if (p.phase == PL_NONE || !p.have_ground) return;
    if (open) p.pulled = true;
    p.bracing = brace != 0; p.turn = (float)turn; p.walk = (float)walk;
    p.acc += MIN((float)dt, 0.1f);
    while (p.acc >= DT) {
        p.acc -= DT;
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
double pl_health(void) { return P->health(); }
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
