#include "world/people.hpp"

#include <algorithm>
#include <cstring>

namespace realdeath {

using namespace vise::natives;

std::vector<NativeHandle> people_near(const Game& game, Vec3 place, float radius)
{
    constexpr int people = 1, most = 64;
    std::vector<NativeHandle> found;
    const auto set = game.read<std::int32_t>(ITEMSETS::CREATE_ITEMSET, true);
    if (!set)
        return found;
    game.run(ENTITY::_GET_ENTITIES_NEAR_POINT, place, radius, *set, people);
    const int size = std::min(game.read<std::int32_t>(ITEMSETS::GET_ITEMSET_SIZE, *set).value_or(0), most);
    for (int i = 0; i < size; ++i)
        if (const auto item = game.read<std::uint64_t>(ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET, i, *set))
            if (const auto person = game.read<NativeHandle>(MISC::_GET_PED_FROM_INDEXED_ITEM, *item); person && person->valid())
                found.push_back(*person);
    game.run(ITEMSETS::DESTROY_ITEMSET, *set);
    return found;
}

std::vector<NativeHandle> passers_by(const World& world, Vec3 place, float radius)
{
    const auto& game = world.game;
    const auto is = [&](std::uint64_t native, NativeHandle person) { return game.read<bool>(native, person).value_or(false); };
    auto people = people_near(game, place, radius);
    std::erase_if(people, [&](NativeHandle person) {
        return person == world.player() || !is(PED::IS_PED_HUMAN, person) || !is(ENTITY::IS_ENTITY_VISIBLE, person) ||
               is(ENTITY::IS_ENTITY_A_MISSION_ENTITY, person) || is(ENTITY::IS_ENTITY_DEAD, person) ||
               game.read<bool>(PED::IS_PED_IN_ANY_VEHICLE, person, false, false, false).value_or(false);
    });
    std::ranges::sort(people, {}, [&](NativeHandle person) { return distance(world.position(person), place); });
    return people;
}

bool Clothes::copy(const Game& game, NativeHandle from)
{
    release(game);
    set = game.read<std::uint32_t>(MISC::_REQUEST_OUTFIT_COLLECTION);
    if (!set || (*set & 0xFFFF) == 0xFFFF) {
        set.reset();
        return false;
    }
    if (game.read<bool>(MISC::_COPY_APPEARANCE_OF_PED_TO_OUTFIT_COLLECTION, from, *set).value_or(false) ||
        game.read<bool>(MISC::_COPY_PED_OUTFIT_TO_COLLECTION, from, *set).value_or(false))
        return true;
    release(game);
    return false;
}

bool Clothes::put_on(const Game& game, NativeHandle person)
{
    constexpr std::uint64_t none = 0;
    const bool worn = set && (game.read<bool>(MISC::_FORCE_APPLY_OUTFIT_AND_OVERRIDES_FROM_COLLECTION_TO_PED, *set, none, person, none, none,
                                              std::uint32_t{0}).value_or(false) ||
                              game.read<bool>(MISC::_FORCE_APPLY_OUTFIT_FROM_COLLECTION_TO_PED, *set, none, person, std::uint32_t{0})
                                  .value_or(false));
    release(game);
    show(game, person);
    return worn;
}

void Clothes::release(const Game& game)
{
    if (set)
        game.run(MISC::_RELEASE_OUTFIT_COLLECTION, *set);
    set.reset();
}

void show(const Game& game, NativeHandle person)
{
    game.run(ENTITY::SET_ENTITY_ALPHA, person, 255, false);
    game.run(ENTITY::SET_ENTITY_VISIBLE, person, true);
}

void calm(const World& world, NativeHandle person)
{
    const auto& game = world.game;
    game.run(PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS, person, true);
    if (const auto group = game.read<std::uint32_t>(PED::GET_PED_RELATIONSHIP_GROUP_HASH, world.player())) {
        game.run(PED::SET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH, person, *group);
        game.run(PED::SET_PED_RELATIONSHIP_GROUP_HASH, person, *group);
    }
    if (!world.seated(person))
        game.run(ENTITY::PLACE_ENTITY_ON_GROUND_PROPERLY, person, false);
}

bool walk_to(const World& world, NativeHandle person, Vec3 place, float pace)
{
    struct alignas(16) {
        std::uint64_t before = 0;
        unsigned char task[0x88]{};
    } walk;
    const auto put = [&](std::size_t at, auto value) { std::memcpy(walk.task + at, &value, sizeof(value)); };
    constexpr float any_heading = 40'000;
    put(0x08, place);
    put(0x18, pace);
    put(0x20, std::int32_t{-1});
    put(0x24, 1.f);
    put(0x2C, any_heading);
    put(0x58, any_heading);
    return world.game.run(TASK::TASK_FOLLOW_NAV_MESH_TO_COORD, person, &walk.task[0]);
}

}
