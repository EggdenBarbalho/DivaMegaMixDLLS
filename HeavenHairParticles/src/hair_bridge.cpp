#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "MMPlusModsShared/rob/rob.hpp"
#include "particle_hashes.h"
#include <Windows.h>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Native MM+ getter call inside Glitter EffectInst::GetExtAnim, verified from
// the installed executable's code and unwind table. No character bones edited.
using Getter = const mat4 *(__fastcall *)(rob_chara *, int);
static Getter original;
static bool initialized;
static int effect_slot(const void *instance)
{
    const auto b = (const unsigned char *)instance;
    for (size_t o = 0; o + 8 <= 0xdc; o += 8)
    {
        uint64_t h;
        memcpy(&h, b + o, 8);
        for (int j = 0; j < 6; j++)
            if (h == particle_hashes[j])
                return j;
    }
    return -1;
}
static bool valid_count(size_t n, size_t limit)
{
    return n > 1 && n <= limit;
}
static bool hair_position(rob_chara *chr, int slot, float out[3])
{
    auto eq = chr->item_equip;
    if (!eq || !eq->item_equip_object)
        return false;
    ExOsageBlock *best = nullptr;
    float best_len = 0;
    int side = slot / 3;
    // Restrict to head/hair equipment: never choose skirt, sleeves or accessories.
    for (int item : {int(ITEM_KAMI), int(ITEM_ATAMA)})
    {
        auto &obj = eq->item_equip_object[item];
        auto &blocks = obj.osage_blocks;
        if (blocks.size() > 128)
            continue;
        for (auto block : blocks)
        {
            if (!block)
                continue;
            auto &rob = block->rob;
            auto &nodes = rob.nodes;
            if (!valid_count(nodes.size(), 128))
                continue;
            int parts = int(rob.osage_setting.parts);
            bool match = parts == side;
            // Long-hair modules can classify both side chains as LONG_C.
            if (!match && parts == int(ROB_OSAGE_PARTS_LONG_C) && block->name)
            {
                match = strstr(block->name, side == 0 ? "_l_" : "_r_") != nullptr;
            }
            if (!match)
                continue;
            float len = 0;
            for (auto &n : nodes)
                len += fabsf(n.length);
            if (len > best_len)
            {
                best_len = len;
                best = block;
            }
        }
    }
    if (!best || best_len < .15f)
        return false;
    auto &nodes = best->rob.nodes;
    const float fractions[3] = {.4f, .65f, .9f};
    float sample = fractions[slot % 3] * float(nodes.size() - 1);
    size_t a = (size_t)sample, b = a + 1 < nodes.size() ? a + 1 : a;
    float t = sample - float(a);
    const float *pa = (const float *)&nodes[a].pos;
    const float *pb = (const float *)&nodes[b].pos;
    for (int k = 0; k < 3; k++)
    {
        out[k] = pa[k] + (pb[k] - pa[k]) * t;
        if (!std::isfinite(out[k]) || fabsf(out[k]) > 100)
            return false;
    }
    return true;
}
static bool inverse_adjust_point(const float *m, const float w[3], float p[3])
{
    if (!m)
        return false;
    // MM+ stores affine translation at float indices 3,7,11. Verified in the
    // installed executable: native Glitter extracts +0x0c,+0x1c,+0x2c after
    // matrix multiplication at 0x1404108b... (not KKdLib's row3 convention).
    double a = m[0], b = m[1], c = m[2], d = m[4], e = m[5], f = m[6], g = m[8], h = m[9], i = m[10];
    double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (fabs(det) < 1e-8)
        return false;
    double x = w[0] - m[3], y = w[1] - m[7], z = w[2] - m[11];
    p[0] = float(((e * i - f * h) * x + (c * h - b * i) * y + (b * f - c * e) * z) / det);
    p[1] = float(((f * g - d * i) * x + (a * i - c * g) * y + (c * d - a * f) * z) / det);
    p[2] = float(((d * h - e * g) * x + (b * g - a * h) * y + (a * e - b * d) * z) / det);
    return true;
}
static bool local_point(rob_chara *chr, const float w[3], float p[3])
{
    auto get_adjust = (const mat4 *(__fastcall *)(rob_chara *))((uintptr_t)GetModuleHandleW(nullptr) + 0x4e2440);
    return inverse_adjust_point((const float *)get_adjust(chr), w, p);
}
static void native_translation_matrix(float m[16], const float p[3])
{
    memset(m, 0, 64);
    m[0] = m[5] = m[10] = m[15] = 1;
    m[3] = p[0];
    m[7] = p[1];
    m[11] = p[2];
}
static void transform_point(const float m[16], const float p[3], float out[3])
{
    for (int k = 0; k < 3; k++)
        out[k] = m[k * 4] * p[0] + m[k * 4 + 1] * p[1] + m[k * 4 + 2] * p[2] + m[k * 4 + 3];
}
static bool arm_trigger_position(rob_chara *chr, int slot, float world[3])
{
    if (slot % 3 == 0)
        return hair_position(chr, slot < 3 ? 1 : 4, world);
    auto get_adjust = (const mat4 *(__fastcall *)(rob_chara *))((uintptr_t)GetModuleHandleW(nullptr) + 0x4e2440);
    int elbow = slot < 3 ? MOT_BONE_E_UDE_L_CP : MOT_BONE_E_UDE_R_CP;
    int wrist = slot < 3 ? MOT_BONE_KL_TE_L_WJ : MOT_BONE_KL_TE_R_WJ;
    const float *hand = (const float *)original(chr, wrist);
    if (!hand)
        return false;
    float local[3] = {hand[3], hand[7], hand[11]};
    if (slot % 3 == 1)
    {
        const float *arm = (const float *)original(chr, elbow);
        if (!arm)
            return false;
        for (int k = 0; k < 3; k++)
            local[k] = (local[k] + arm[k * 4 + 3]) * .5f;
    }
    const float *adjust = (const float *)get_adjust(chr);
    if (!adjust)
        return false;
    transform_point(adjust, local, world);
    for (int k = 0; k < 3; k++)
        if (!std::isfinite(world[k]) || fabsf(world[k]) > 100)
            return false;
    return true;
}
static bool attachment_position(rob_chara *chr, int slot, float world[3])
{
    return hair_position(chr, slot, world);
}
struct BurstState
{
    const void *actor;
    float frame, left[3], right[3], distance, last_emit, burst_frame;
    unsigned serial;
    bool ready;
};
static unsigned hair_burst(BurstState &s, const void *actor, float frame, const float left[3], const float right[3])
{
    float dt = (frame - s.frame) / 60.0f;
    if (!s.ready || s.actor != actor || dt < 0 || dt > .25f)
    {
        s = {};
        s.actor = actor;
        s.frame = frame;
        s.last_emit = frame;
        s.burst_frame = -1000;
        s.ready = true;
        memcpy(s.left, left, 12);
        memcpy(s.right, right, 12);
        return 0;
    }
    if (dt <= 0)
        return fabsf(frame - s.burst_frame) < .001f ? s.serial : 0;
    float ld = 0, rd = 0;
    for (int k = 0; k < 3; k++)
    {
        float l = left[k] - s.left[k], r = right[k] - s.right[k];
        ld += l * l;
        rd += r * r;
    }
    float distance = sqrtf(ld > rd ? ld : rd);
    s.frame = frame;
    memcpy(s.left, left, 12);
    memcpy(s.right, right, 12);
    if (distance > .5f || distance / dt < .15f)
    {
        s.distance = 0;
        return 0;
    }
    s.distance += distance;
    if (s.distance < .12f || frame - s.last_emit < 36)
        return 0;
    s.distance = 0;
    s.last_emit = frame;
    s.burst_frame = frame;
    return ++s.serial;
}
static int burst_share(unsigned serial, int slot)
{
    return serial ? 1 + ((slot - int(serial % 6) + 6) % 6 < int(serial & 1 ? 3 : 2)) : 0;
}
struct MovementState
{
    const void *instance;
    float frame, pos[3], speed, distance, last_emit;
    bool active, ready;
};
static bool movement_gate(MovementState &state, const void *instance, float frame, const float p[3])
{
    if (!std::isfinite(frame))
        return false;
    float dt = (frame - state.frame) / 60.0f;
    if (!state.ready || state.instance != instance || dt < 0 || dt > .25f)
    {
        state = {};
        state.instance = instance;
        state.frame = frame;
        memcpy(state.pos, p, 12);
        state.ready = true;
        return false;
    }
    if (dt <= 0)
        return state.active;
    float d2 = 0;
    for (int k = 0; k < 3; k++)
    {
        float d = p[k] - state.pos[k];
        d2 += d * d;
    }
    float distance = sqrtf(d2);
    state.frame = frame;
    memcpy(state.pos, p, 12);
    if (distance > .5f)
    {
        state.speed = 0;
        state.active = false;
        return false;
    } // Seek/teleport: no burst.
    state.speed = distance / dt;
    if (state.speed < .2f)
    {
        state.distance = 0;
        state.active = false;
        return false;
    }
    state.distance += distance;
    state.active = state.distance >= .06f && (frame - state.last_emit) >= 8.4f;
    if (state.active)
    {
        state.distance = 0;
        state.last_emit = frame;
    }
    return state.active;
}
static bool emission_gate(void *instance, int slot, int burst_count)
{
    // Native EffectInst emitter vector +0xc0/+0xc8 (0x14040fd55), and
    // native EmitParticle reads particles_per_emission at +0x148 (0x14041210c).
    // These generated emitters have no PPE animation; particles already alive
    // keep their own lifetime/alpha curves and are never moved or cleared here.
    auto b = (uint8_t *)instance;
    uintptr_t begin, end;
    memcpy(&begin, b + 0xc0, 8);
    memcpy(&end, b + 0xc8, 8);
    size_t expected = slot % 3 == 0 ? 3 : 4;
    if (end < begin || end - begin != expected * 8)
        return false;
    static unsigned selected[6] = {};
    unsigned pick = selected[slot] % expected;
    for (size_t j = 0; j < expected; j++)
    {
        uintptr_t emitter;
        memcpy(&emitter, (void *)(begin + j * 8), 8);
        if (!emitter)
            return false;
        float count = j == pick ? float(burst_count) : 0.0f, interval = 1;
        memcpy((void *)(emitter + 0x148), &count, 4);
        memcpy((void *)(emitter + 0x144), &interval, 4);
    }
    if (burst_count)
        selected[slot]++;
    return true;
}
static const mat4 *__fastcall bridge(rob_chara *chr, int index, const void *instance)
{
    int slot = -1;
    __try
    {
        slot = effect_slot(instance);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return original(chr, index);
    }
    if (slot < 0)
        return original(chr, index);
    static float matrices[6][16];
    static BurstState bursts = {};
    float w[3], p[3];
    bool found = false;
    __try
    {
        found = attachment_position(chr, slot, w) && local_point(chr, w, p);
        float frame;
        memcpy(&frame, (const uint8_t *)instance + 0x40, 4);
        float left[3], right[3];
        unsigned serial = 0;
        if (arm_trigger_position(chr, 2, left) && arm_trigger_position(chr, 5, right))
            serial = hair_burst(bursts, chr, frame, left, right);
        int count = found ? burst_share(serial, slot) : 0;
        emission_gate((void *)instance, slot, count);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        found = false;
    }
    if (!found)
    {
        static const float hidden[16] = {1, 0, 0, 0, 0, 1, 0, -10000, 0, 0, 1, 0, 0, 0, 0, 1};
        return (const mat4 *)hidden;
    }
    native_translation_matrix(matrices[slot], p);
    return (const mat4 *)matrices[slot];
}
extern "C" __declspec(dllexport) void PreInit()
{
    if (initialized)
        return;
    initialized = true;
    const auto base = (uintptr_t)GetModuleHandleW(nullptr);
    auto call = (uint8_t *)(base + 0x410895);
    const uint8_t expected[5] = {0xe8, 0x96, 0x1a, 0x0d, 0x00};
    if (memcmp(call, expected, 5))
    {
        return;
    }
    const uint8_t ppe_read[9] = {0xf3, 0x44, 0x0f, 0x2c, 0xb1, 0x48, 0x01, 0x00, 0x00};
    if (memcmp((void *)(base + 0x41210c), ppe_read, 9))
    {
        return;
    }
    original = (Getter)(base + 0x4e2330);
    void *relay = nullptr;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity;
    for (uintptr_t delta = gran; delta < 0x70000000; delta += gran)
    {
        uintptr_t pos = (base + 0x410895 + delta) & ~(gran - 1);
        relay = VirtualAlloc((void *)pos, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (relay)
            break;
    }
    if (!relay)
    {
        return;
    }
    uint8_t code[15] = {0x49, 0x89, 0xd8, 0x48, 0xb8};
    auto addr = (uintptr_t)&bridge;
    memcpy(code + 5, &addr, 8);
    code[13] = 0xff;
    code[14] = 0xe0;
    memcpy(relay, code, sizeof code);
    DWORD old;
    VirtualProtect(relay, 4096, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), relay, 15);
    int64_t relative = (int64_t)(uintptr_t)relay - (int64_t)((uintptr_t)call + 5);
    if (relative < INT32_MIN || relative > INT32_MAX)
    {
        return;
    }
    if (!VirtualProtect(call, 5, PAGE_EXECUTE_READWRITE, &old))
    {
        return;
    }
    call[0] = 0xe8;
    int32_t displacement = (int32_t)relative;
    memcpy(call + 1, &displacement, 4);
    DWORD temp;
    VirtualProtect(call, 5, old, &temp);
    FlushInstructionCache(GetCurrentProcess(), call, 5);
}
BOOL WINAPI DllMain(HMODULE m, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(m);
    }
    return TRUE;
}

#ifdef HEAVEN_BRIDGE_TEST
// Exercise the exact native layouts without loading or launching the game.
static void fake_vec(void *where, void *begin, size_t bytes)
{
    uintptr_t v[3] = {(uintptr_t)begin, (uintptr_t)begin + bytes, (uintptr_t)begin + bytes};
    memcpy(where, v, sizeof v);
}
int main()
{
    alignas(16) uint8_t chr_mem[sizeof(rob_chara)] = {};
    auto chr = (rob_chara *)chr_mem;
    alignas(16) uint8_t eq_mem[sizeof(rob_chara_item_equip)] = {};
    auto eq = (rob_chara_item_equip *)eq_mem;
    alignas(16) uint8_t objs_mem[sizeof(rob_chara_item_equip_object) * 31] = {};
    auto objs = (rob_chara_item_equip_object *)objs_mem;
    alignas(16) uint8_t blocks_mem[sizeof(ExOsageBlock) * 2] = {};
    alignas(16) uint8_t nodes_mem[sizeof(RobOsageNode) * 20] = {};
    ExOsageBlock *blocks[2] = {(ExOsageBlock *)blocks_mem, (ExOsageBlock *)(blocks_mem + sizeof(ExOsageBlock))};
    chr->item_equip = eq;
    eq->item_equip_object = objs;
    fake_vec(&objs[ITEM_KAMI].osage_blocks, blocks, sizeof blocks);
    for (int side = 0; side < 2; side++)
    {
        auto block = blocks[side];
        block->rob.osage_setting.parts = (rob_osage_parts)side;
        auto ns = (RobOsageNode *)(nodes_mem + side * 10 * sizeof(RobOsageNode));
        fake_vec(&block->rob.nodes, ns, 10 * sizeof(RobOsageNode));
        for (int j = 0; j < 10; j++)
        {
            ns[j].length = .1f;
            auto p = (float *)&ns[j].pos;
            p[0] = side ? -.5f : .5f;
            p[1] = 1.5f - j * .1f;
            p[2] = .1f;
        }
    }
    for (int slot = 0; slot < 6; slot++)
    {
        uint64_t instance[32] = {};
        instance[9] = particle_hashes[slot];
        if (effect_slot(instance) != slot)
            return 10 + slot;
        float p[3];
        if (!hair_position(chr, slot, p))
            return 20 + slot;
        float fractions[3] = {.4f, .65f, .9f};
        if (fabsf(p[1] - (1.5f - fractions[slot % 3] * .9f)) > 1e-5f)
            return 30 + slot;
        if (fabsf(p[0] - (slot < 3 ? .5f : -.5f)) > 1e-5f)
            return 40 + slot;
    }
    for (int side = 0; side < 2; side++)
    {
        blocks[side]->rob.osage_setting.parts = ROB_OSAGE_PARTS_LONG_C;
        blocks[side]->name = side ? "c_hair_long_r_01_osg" : "c_hair_long_l_01_osg";
    }
    for (int slot = 0; slot < 6; slot++)
    {
        float p[3];
        if (!hair_position(chr, slot, p))
            return 50 + slot;
    }
    uint64_t other[32] = {};
    if (effect_slot(other) != -1)
        return 60;
    // Native consumer uses adjust * bone, extracting indices 3/7/11. Check
    // translation, rotation, nonuniform scale and a second moving position.
    const float adjust[16] = {0, -2, 0, .4f, 3, 0, 0, -.7f, 0, 0, 4, .9f, 0, 0, 0, 1};
    for (int sample = 0; sample < 2; sample++)
    {
        const float world[3] = {.2f + sample * .6f, 1.2f - sample * .3f, -.1f + sample * .2f};
        float local[3], bone[16], result[16] = {};
        if (!inverse_adjust_point(adjust, world, local))
            return 70;
        native_translation_matrix(bone, local);
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                for (int k = 0; k < 4; k++)
                    result[4 * r + c] += adjust[4 * r + k] * bone[4 * k + c];
        for (int k = 0; k < 3; k++)
            if (fabsf(result[4 * k + 3] - world[k]) > 1e-5f)
                return 71 + k;
        if (bone[12] != 0 || bone[13] != 0 || bone[14] != 0 || bone[15] != 1)
            return 74;
    }
    fake_vec(&objs[ITEM_KAMI].osage_blocks, nullptr, 0);
    float p[3];
    if (hair_position(chr, 0, p))
        return 61;
    // Movement gating: idle, jitter, movement, stopping and seeking at 30/60/120fps.
    for (int fps : {30, 60, 120})
    {
        MovementState state = {};
        float pos[3] = {0, 1, 0};
        float frame = 0, step = 60.0f / fps;
        for (int j = 0; j < fps; j++, frame += step)
        {
            pos[0] = j % 2 ? .00005f : 0;
            if (movement_gate(state, chr, frame, pos))
                return 80;
        }
        int pulses = 0;
        for (int j = 0; j < fps; j++, frame += step)
        {
            pos[0] += .3f / fps;
            if (movement_gate(state, chr, frame, pos))
                pulses++;
        }
        if (pulses < 3 || pulses > 5)
            return 81;
        for (int j = 0; j < fps; j++, frame += step)
            movement_gate(state, chr, frame, pos);
        if (state.active)
            return 82;
        if (movement_gate(state, chr, 0, pos))
            return 83;
    }
    uint64_t effect_instance[32] = {};
    uint8_t emitters[4][0x160] = {};
    uintptr_t emitter_ptrs[4];
    for (int j = 0; j < 4; j++)
        emitter_ptrs[j] = (uintptr_t)emitters[j];
    fake_vec((uint8_t *)effect_instance + 0xc0, emitter_ptrs, sizeof emitter_ptrs);
    for (bool active : {false, true, false})
    {
        if (!emission_gate(effect_instance, 1, active))
            return 84;
        float sum = 0;
        for (int j = 0; j < 4; j++)
        {
            float count;
            memcpy(&count, emitters[j] + 0x148, 4);
            sum += count;
        }
        if (sum != (active ? 1.0f : 0.0f))
            return 85;
    }
    if (emission_gate(effect_instance, 0, true))
        return 86; // A wrong layout is rejected.
    for (int fps : {30, 60, 120})
    {
        BurstState s = {};
        float left[3] = {0, 1, 0}, right[3] = {0, 1, 0};
        float frame = 0, step = 60.f / fps;
        int total_bursts = 0;
        for (int j = 0; j < fps; j++, frame += step)
            if (hair_burst(s, chr, frame, left, right))
                return 90;
        for (int j = 0; j < fps * 3; j++, frame += step)
        {
            left[0] += .5f / fps;
            unsigned serial = hair_burst(s, chr, frame, left, right);
            if (serial)
            {
                total_bursts++;
                int total = 0;
                for (int slot = 0; slot < 6; slot++)
                {
                    unsigned again = hair_burst(s, chr, frame, left, right);
                    if (again != serial)
                        return 91;
                    total += burst_share(serial, slot);
                }
                if (total != (serial & 1 ? 9 : 8))
                    return 92;
            }
        }
        if (total_bursts < 3 || total_bursts > 5)
            return 93;
        for (int j = 0; j < fps; j++, frame += step)
            if (hair_burst(s, chr, frame, left, right))
                return 94;
    }
    puts("PASS: native anchors/transforms; idle/stop and 8-or-9 total per shared burst, 0.6s spacing, 30/60/120fps");
    return 0;
}
#endif
