#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace features::misc::buy_logic
{
struct weapon { const char* name; const char* icon; std::uint16_t definition; };
inline constexpr std::array<weapon,36> weapons{{
    weapon{"None",nullptr,0}, {"AK-47","W",7}, {"Galil AR","Q",13}, {"SG 553","V",39}, {"G3SG1","X",11},
    {"M4A4","S",16}, {"M4A1-S","T",60}, {"FAMAS","R",10}, {"AUG","U",8}, {"SCAR-20","Y",38},
    {"AWP","Z",9}, {"SSG 08","a",40}, {"MAC-10","K",17}, {"MP9","P",34}, {"MP7","N",33},
    {"MP5-SD","N",23}, {"UMP-45","L",24}, {"P90","O",19}, {"PP-Bizon","M",26}, {"Nova","e",35},
    {"XM1014","b",25}, {"Sawed-Off","c",29}, {"MAG-7","d",27}, {"Negev","f",28}, {"M249","g",14},
    {"Glock-18","D",4}, {"USP-S","G",61}, {"P2000","E",32}, {"P250","F",36}, {"Tec-9","H",30},
    {"Five-SeveN","C",3}, {"CZ75-Auto","I",63}, {"Desert Eagle","A",1}, {"R8 Revolver","J",64},
    {"Dual Berettas","B",2}, {"Zeus x27","h",31}
}};

[[nodiscard]] constexpr bool matches_menu_name(std::uint16_t definition, std::string_view caption) noexcept
{
    if (!definition || caption.empty()) return false;
    for (const auto& item : weapons)
        if (item.definition == definition && caption == item.name) return true;
    return definition == 7 && (caption == "#SFUI_WPNHUD_AK47" || caption == "SFUI_WPNHUD_AK47");
}
struct slot { std::uint16_t team{}, position{}, definition{}; bool operator==(const slot&) const = default; };
struct shortcut { std::uint16_t category{}, item{}; bool operator==(const shortcut&) const = default; };
struct category { std::uint16_t first{}, last{}; };

inline constexpr std::array<category,5> categories{{{32,35}, {2,6}, {8,12}, {14,18}, {26,30}}};
[[nodiscard]] constexpr std::optional<shortcut> keys_for_slot(std::uint16_t position) noexcept
{
    for (std::size_t i=0;i<categories.size();++i)
        if (position>=categories[i].first && position<=categories[i].last)
            return shortcut{static_cast<std::uint16_t>('1'+i),static_cast<std::uint16_t>('1'+position-categories[i].first)};
    return std::nullopt;
}
[[nodiscard]] inline std::optional<shortcut> resolve(std::span<const slot> slots,int team,std::uint16_t definition)
{
    std::optional<shortcut> found;
    for (const auto& row:slots)
        if (row.team==team && row.definition==definition && definition)
        {
            auto key=keys_for_slot(row.position);
            if (!key || found) return std::nullopt;
            found=key;
        }
    return found;
}
struct wire_layout { std::uint32_t vector{}, team{}, position{}, definition{}; };
template<class Reader>
[[nodiscard]] std::optional<std::vector<slot>> read(std::uintptr_t services,wire_layout layout,Reader&& copy,
                                                    std::uint32_t* failure=nullptr,
                                                    std::vector<slot>* rows=nullptr)
{

    const auto fail=[&](const std::uint32_t code){ if (failure) *failure=code; return std::nullopt; };
    if (failure) *failure=0;
    if (rows) rows->clear();

    if (!services || !layout.vector || layout.team!=0x30 || layout.position!=0x32 || layout.definition!=0x34)
        return fail(1);
    struct header { std::int32_t count{},reserved{}; std::uintptr_t data{}; } before{},after{};
    if (!copy(services+layout.vector,&before,sizeof(before))) return fail(2);
    if (before.count<=0 || before.count>256 || before.data<0x10000) return fail(3);
    constexpr std::size_t stride=0x38;
    std::vector<std::byte> bytes(static_cast<std::size_t>(before.count)*stride);
    if (!copy(before.data,bytes.data(),bytes.size())) return fail(4);
    if (!copy(services+layout.vector,&after,sizeof(after)) ||
        before.count!=after.count || before.data!=after.data) return fail(5);
    std::vector<slot> slots;
    slots.reserve(before.count);
    for(int i=0;i<before.count;++i)
    {
        slot row{};
        std::memcpy(&row,bytes.data()+i*stride+layout.team,sizeof(row));
        if ((row.team==2 || row.team==3) && row.definition)
        {
            if (rows) rows->push_back(row);
            if (keys_for_slot(row.position))
            {
                for (const auto& existing:slots)
                    if (existing.team==row.team && existing.position==row.position) return fail(6);
                slots.push_back(row);
            }
        }
    }
    if (slots.empty()) return fail(7);
    return std::optional{std::move(slots)};
}
}
