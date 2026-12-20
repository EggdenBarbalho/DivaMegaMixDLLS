#pragma once

#include <cstddef>
#include <cstdint>

// Read-only views of the fields consumed by the MM+ x64 hair bridge.
// Only Item and Node are indexed by stride. Other views end at the last
// required field. Verify these offsets again when changing game versions.
namespace game
{
constexpr int headSlot = 1, hairSlot = 15, centerChain = 3;
constexpr int leftElbow = 109, leftWrist = 110, rightElbow = 145, rightWrist = 146;

template <typename T> struct Range
{
    T *first;
    T *last;

    bool valid() const
    {
        auto start = reinterpret_cast<std::uintptr_t>(first);
        auto finish = reinterpret_cast<std::uintptr_t>(last);
        return start && finish > start && (finish - start) % sizeof(T) == 0 &&
               finish - start <= 128 * sizeof(T);
    }

    std::size_t size() const { return last - first; }
    T *begin() const { return first; }
    T *end() const { return last; }
};

struct Node
{
    float length;
    float position[3];
    std::byte unused[448];
};

struct Chain
{
    std::byte prefix[24];
    const char *name;
    std::byte beforeNodes[128];
    Range<Node> nodes;
    std::byte beforeSide[592];
    int side;
};

struct Item
{
    std::byte prefix[344];
    Range<Chain *> chains;
    std::byte unused[160];
};

struct Equipment
{
    std::byte prefix[16];
    Item *items;
};

struct Character
{
    std::byte prefix[48];
    Equipment *equipment;
};

static_assert(sizeof(void *) == 8);
static_assert(offsetof(Character, equipment) == 48 && offsetof(Equipment, items) == 16);
static_assert(offsetof(Item, chains) == 344 && sizeof(Item) == 520);
static_assert(offsetof(Chain, name) == 24 && offsetof(Chain, nodes) == 160 && offsetof(Chain, side) == 768);
static_assert(offsetof(Node, position) == 4 && sizeof(Node) == 464);
}
