/*
 * Lua module for MQCharinfo: require("plugin.charinfo")
 * Exposes GetInfo, GetPeers, GetPeerCnt, GetInjuredPeers. Peer table from GetInfo includes
 * Stacks/StacksPet/HasBuff/GetBuffDuration/HasPetBuff/GetPetBuffDuration.
 * Peer data is bound as usertypes (CharinfoPeer) so Lua reads from C++ without table copies.
 *
 * IMPORTANT (do not change without testing require("plugin.charinfo") and the loader):
 * - CreateLuaModule must be exported as "CreateLuaModule" so MQ2Lua's GetPluginProc(..., "CreateLuaModule") finds it.
 * - PLUGIN_API (extern "C" __declspec(dllexport)) is used on purpose: it exports the unmangled name. VC++ warns
 *   C4190 (C linkage with C++ return type) but it works. Do not replace with __declspec(dllexport) alone or add
 *   a .def unless the export actually fails.
 */

#include "Charinfo.h"
#include "CharinfoPeer.h"
#include "Watchers.h"
#include "mq/Plugin.h"

#include <eqlib/game/Spells.h>

#include <sol/sol.hpp>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <tuple>
#include <vector>

using namespace mq::proto::charinfo;

namespace {

// Helper for CharinfoPeer field properties: nil if invalidated, otherwise returns the field value.
template <typename MemberT>
auto MakePeerFieldProperty(MemberT charinfo::CharinfoPeer::* member)
{
	return sol::property([member](const charinfo::CharinfoPeer& peer, sol::this_state L) {
		if (peer.invalidated())
			return sol::make_object(L, sol::lua_nil);
		return sol::make_object(L, peer.*member);
	});
}

// Helper for CharinfoPeer container properties exposed as Lua arrays (1-based indices).
template <typename ContainerMember>
auto MakePeerTableProperty(ContainerMember charinfo::CharinfoPeer::* member)
{
	return sol::property([member](const charinfo::CharinfoPeer& peer, sol::this_state L) {
		if (peer.invalidated())
			return sol::make_object(L, sol::lua_nil);

		sol::state_view sv(L);
		sol::table arr = sv.create_table();

		const auto& container = peer.*member;
		for (size_t i = 0; i < container.size(); ++i)
			arr[i + 1] = container[i];

		return sol::make_object(L, arr);
	});
}

static void RegisterCharInfoUsertypes(sol::state_view L)
{
	// Nested types (no constructor; used as members of CharinfoPeer).
	L.new_usertype<charinfo::PeerSpellInfo>(
		"PeerSpellInfo", sol::no_constructor,
		"Name", &charinfo::PeerSpellInfo::name,
		"ID", &charinfo::PeerSpellInfo::id,
		"Category", &charinfo::PeerSpellInfo::category,
		"Level", &charinfo::PeerSpellInfo::level,
		sol::meta_function::equal_to, [](const charinfo::PeerSpellInfo& a, const charinfo::PeerSpellInfo& b) { return std::tie(a.name, a.id, a.category, a.level) == std::tie(b.name, b.id, b.category, b.level); },
		sol::meta_function::less_than, [](const charinfo::PeerSpellInfo& a, const charinfo::PeerSpellInfo& b) { return std::tie(a.name, a.id, a.category, a.level) < std::tie(b.name, b.id, b.category, b.level); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerSpellInfo& a, const charinfo::PeerSpellInfo& b) { return std::tie(a.name, a.id, a.category, a.level) <= std::tie(b.name, b.id, b.category, b.level); });

	L.new_usertype<charinfo::PeerBuffEntry>(
		"PeerBuffEntry", sol::no_constructor,
		"Spell", &charinfo::PeerBuffEntry::spell,
		"Duration", &charinfo::PeerBuffEntry::duration,
		sol::meta_function::equal_to, [](const charinfo::PeerBuffEntry& a, const charinfo::PeerBuffEntry& b) { return a.duration == b.duration && std::tie(a.spell.name, a.spell.id, a.spell.category, a.spell.level) == std::tie(b.spell.name, b.spell.id, b.spell.category, b.spell.level); },
		sol::meta_function::less_than, [](const charinfo::PeerBuffEntry& a, const charinfo::PeerBuffEntry& b) { return std::tie(a.duration, a.spell.name, a.spell.id) < std::tie(b.duration, b.spell.name, b.spell.id); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerBuffEntry& a, const charinfo::PeerBuffEntry& b) { return std::tie(a.duration, a.spell.name, a.spell.id) <= std::tie(b.duration, b.spell.name, b.spell.id); });

	L.new_usertype<charinfo::PeerClassInfo>(
		"PeerClassInfo", sol::no_constructor,
		"Name", &charinfo::PeerClassInfo::name,
		"ShortName", &charinfo::PeerClassInfo::short_name,
		"ID", &charinfo::PeerClassInfo::id,
		sol::meta_function::equal_to, [](const charinfo::PeerClassInfo& a, const charinfo::PeerClassInfo& b) { return std::tie(a.name, a.short_name, a.id) == std::tie(b.name, b.short_name, b.id); },
		sol::meta_function::less_than, [](const charinfo::PeerClassInfo& a, const charinfo::PeerClassInfo& b) { return std::tie(a.name, a.short_name, a.id) < std::tie(b.name, b.short_name, b.id); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerClassInfo& a, const charinfo::PeerClassInfo& b) { return std::tie(a.name, a.short_name, a.id) <= std::tie(b.name, b.short_name, b.id); });

	L.new_usertype<charinfo::PeerTargetInfo>(
		"PeerTargetInfo", sol::no_constructor,
		"Name", &charinfo::PeerTargetInfo::name,
		"ID", &charinfo::PeerTargetInfo::id,
		sol::meta_function::equal_to, [](const charinfo::PeerTargetInfo& a, const charinfo::PeerTargetInfo& b) { return std::tie(a.name, a.id) == std::tie(b.name, b.id); },
		sol::meta_function::less_than, [](const charinfo::PeerTargetInfo& a, const charinfo::PeerTargetInfo& b) { return std::tie(a.name, a.id) < std::tie(b.name, b.id); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerTargetInfo& a, const charinfo::PeerTargetInfo& b) { return std::tie(a.name, a.id) <= std::tie(b.name, b.id); });

	L.new_usertype<charinfo::PeerZoneInfo>(
		"PeerZoneInfo", sol::no_constructor,
		"Name", &charinfo::PeerZoneInfo::name,
		"ShortName", &charinfo::PeerZoneInfo::short_name,
		"ID", &charinfo::PeerZoneInfo::id,
		"InstanceID", &charinfo::PeerZoneInfo::instance_id,
		"X", &charinfo::PeerZoneInfo::x,
		"Y", &charinfo::PeerZoneInfo::y,
		"Z", &charinfo::PeerZoneInfo::z,
		"Heading", &charinfo::PeerZoneInfo::heading,
		"Distance", sol::property([](const charinfo::PeerZoneInfo &z, sol::this_state L) {
			if (z.distance < 0)
				return sol::make_object(L, sol::lua_nil);
			return sol::make_object(L, z.distance); }),
		sol::meta_function::equal_to, [](const charinfo::PeerZoneInfo& a, const charinfo::PeerZoneInfo& b) { return std::tie(a.name, a.short_name, a.id, a.instance_id, a.x, a.y, a.z, a.heading, a.distance) == std::tie(b.name, b.short_name, b.id, b.instance_id, b.x, b.y, b.z, b.heading, b.distance); },
		sol::meta_function::less_than, [](const charinfo::PeerZoneInfo& a, const charinfo::PeerZoneInfo& b) { return std::tie(a.name, a.short_name, a.id, a.instance_id, a.x, a.y, a.z, a.heading, a.distance) < std::tie(b.name, b.short_name, b.id, b.instance_id, b.x, b.y, b.z, b.heading, b.distance); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerZoneInfo& a, const charinfo::PeerZoneInfo& b) { return std::tie(a.name, a.short_name, a.id, a.instance_id, a.x, a.y, a.z, a.heading, a.distance) <= std::tie(b.name, b.short_name, b.id, b.instance_id, b.x, b.y, b.z, b.heading, b.distance); });

	L.new_usertype<charinfo::PeerExperienceInfo>(
		"PeerExperienceInfo", sol::no_constructor,
		"PctExp", &charinfo::PeerExperienceInfo::pct_exp,
		"PctAAExp", &charinfo::PeerExperienceInfo::pct_aa_exp,
		"PctGroupLeaderExp", &charinfo::PeerExperienceInfo::pct_group_leader_exp,
		"TotalAA", &charinfo::PeerExperienceInfo::total_aa,
		"AASpent", &charinfo::PeerExperienceInfo::aa_spent,
		"AAUnused", &charinfo::PeerExperienceInfo::aa_unused,
		"AAAssigned", &charinfo::PeerExperienceInfo::aa_assigned,
		sol::meta_function::equal_to, [](const charinfo::PeerExperienceInfo& a, const charinfo::PeerExperienceInfo& b) { return std::tie(a.pct_exp, a.pct_aa_exp, a.pct_group_leader_exp, a.total_aa, a.aa_spent, a.aa_unused, a.aa_assigned) == std::tie(b.pct_exp, b.pct_aa_exp, b.pct_group_leader_exp, b.total_aa, b.aa_spent, b.aa_unused, b.aa_assigned); },
		sol::meta_function::less_than, [](const charinfo::PeerExperienceInfo& a, const charinfo::PeerExperienceInfo& b) { return std::tie(a.pct_exp, a.pct_aa_exp, a.pct_group_leader_exp, a.total_aa, a.aa_spent, a.aa_unused, a.aa_assigned) < std::tie(b.pct_exp, b.pct_aa_exp, b.pct_group_leader_exp, b.total_aa, b.aa_spent, b.aa_unused, b.aa_assigned); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerExperienceInfo& a, const charinfo::PeerExperienceInfo& b) { return std::tie(a.pct_exp, a.pct_aa_exp, a.pct_group_leader_exp, a.total_aa, a.aa_spent, a.aa_unused, a.aa_assigned) <= std::tie(b.pct_exp, b.pct_aa_exp, b.pct_group_leader_exp, b.total_aa, b.aa_spent, b.aa_unused, b.aa_assigned); });

	L.new_usertype<charinfo::PeerMakeCampInfo>(
		"PeerMakeCampInfo", sol::no_constructor,
		"Status", &charinfo::PeerMakeCampInfo::status,
		"X", &charinfo::PeerMakeCampInfo::x,
		"Y", &charinfo::PeerMakeCampInfo::y,
		"Radius", &charinfo::PeerMakeCampInfo::radius,
		"Distance", &charinfo::PeerMakeCampInfo::distance,
		sol::meta_function::equal_to, [](const charinfo::PeerMakeCampInfo& a, const charinfo::PeerMakeCampInfo& b) { return std::tie(a.status, a.x, a.y, a.radius, a.distance) == std::tie(b.status, b.x, b.y, b.radius, b.distance); },
		sol::meta_function::less_than, [](const charinfo::PeerMakeCampInfo& a, const charinfo::PeerMakeCampInfo& b) { return std::tie(a.status, a.x, a.y, a.radius, a.distance) < std::tie(b.status, b.x, b.y, b.radius, b.distance); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerMakeCampInfo& a, const charinfo::PeerMakeCampInfo& b) { return std::tie(a.status, a.x, a.y, a.radius, a.distance) <= std::tie(b.status, b.x, b.y, b.radius, b.distance); });

	L.new_usertype<charinfo::PeerMacroInfo>(
		"PeerMacroInfo", sol::no_constructor,
		"MacroState", &charinfo::PeerMacroInfo::macro_state,
		"MacroName", &charinfo::PeerMacroInfo::macro_name,
		sol::meta_function::equal_to, [](const charinfo::PeerMacroInfo& a, const charinfo::PeerMacroInfo& b) { return std::tie(a.macro_state, a.macro_name) == std::tie(b.macro_state, b.macro_name); },
		sol::meta_function::less_than, [](const charinfo::PeerMacroInfo& a, const charinfo::PeerMacroInfo& b) { return std::tie(a.macro_state, a.macro_name) < std::tie(b.macro_state, b.macro_name); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerMacroInfo& a, const charinfo::PeerMacroInfo& b) { return std::tie(a.macro_state, a.macro_name) <= std::tie(b.macro_state, b.macro_name); });

	L.new_usertype<charinfo::PeerLuaScriptInfo>(
		"PeerLuaScriptInfo", sol::no_constructor,
		"PID", &charinfo::PeerLuaScriptInfo::pid,
		"Name", &charinfo::PeerLuaScriptInfo::name,
		"Path", &charinfo::PeerLuaScriptInfo::path,
		"Status", &charinfo::PeerLuaScriptInfo::status,
		"Arguments", [](const charinfo::PeerLuaScriptInfo& script, sol::this_state L) {
			sol::state_view sv(L);
			sol::table arr = sv.create_table();
			for (size_t i = 0; i < script.arguments.size(); ++i)
				arr[i + 1] = script.arguments[i];
			return arr;
		},
		sol::meta_function::equal_to, [](const charinfo::PeerLuaScriptInfo& a, const charinfo::PeerLuaScriptInfo& b) {
			return std::tie(a.pid, a.name, a.path, a.status, a.arguments) == std::tie(b.pid, b.name, b.path, b.status, b.arguments);
		},
		sol::meta_function::less_than, [](const charinfo::PeerLuaScriptInfo& a, const charinfo::PeerLuaScriptInfo& b) {
			return std::tie(a.pid, a.name, a.path, a.status, a.arguments) < std::tie(b.pid, b.name, b.path, b.status, b.arguments);
		},
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerLuaScriptInfo& a, const charinfo::PeerLuaScriptInfo& b) {
			return std::tie(a.pid, a.name, a.path, a.status, a.arguments) <= std::tie(b.pid, b.name, b.path, b.status, b.arguments);
		});

	L.new_usertype<charinfo::PeerLuaInfo>(
		"PeerLuaInfo", sol::no_constructor,
		"Scripts", [](const charinfo::PeerLuaInfo& lua, sol::this_state L) {
			sol::state_view sv(L);
			sol::table arr = sv.create_table();
			for (size_t i = 0; i < lua.scripts.size(); ++i)
				arr[i + 1] = lua.scripts[i];
			return arr;
		},
		sol::meta_function::equal_to, [](const charinfo::PeerLuaInfo& a, const charinfo::PeerLuaInfo& b) {
			return a.scripts.size() == b.scripts.size()
				&& std::equal(a.scripts.begin(), a.scripts.end(), b.scripts.begin(),
					[](const charinfo::PeerLuaScriptInfo& lhs, const charinfo::PeerLuaScriptInfo& rhs) {
						return std::tie(lhs.pid, lhs.name, lhs.path, lhs.status, lhs.arguments)
							== std::tie(rhs.pid, rhs.name, rhs.path, rhs.status, rhs.arguments);
					});
		},
		sol::meta_function::less_than, [](const charinfo::PeerLuaInfo& a, const charinfo::PeerLuaInfo& b) {
			return std::lexicographical_compare(a.scripts.begin(), a.scripts.end(), b.scripts.begin(), b.scripts.end(),
				[](const charinfo::PeerLuaScriptInfo& lhs, const charinfo::PeerLuaScriptInfo& rhs) {
					return std::tie(lhs.pid, lhs.name, lhs.path, lhs.status, lhs.arguments)
						< std::tie(rhs.pid, rhs.name, rhs.path, rhs.status, rhs.arguments);
				});
		},
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerLuaInfo& a, const charinfo::PeerLuaInfo& b) {
			return !std::lexicographical_compare(b.scripts.begin(), b.scripts.end(), a.scripts.begin(), a.scripts.end(),
				[](const charinfo::PeerLuaScriptInfo& lhs, const charinfo::PeerLuaScriptInfo& rhs) {
					return std::tie(lhs.pid, lhs.name, lhs.path, lhs.status, lhs.arguments)
						< std::tie(rhs.pid, rhs.name, rhs.path, rhs.status, rhs.arguments);
				});
		});

	L.new_usertype<charinfo::PeerGemEntry>(
		"PeerGemEntry", sol::no_constructor,
		"ID", &charinfo::PeerGemEntry::id,
		"Name", &charinfo::PeerGemEntry::name,
		"Category", &charinfo::PeerGemEntry::category,
		"Level", &charinfo::PeerGemEntry::level,
		sol::meta_function::equal_to, [](const charinfo::PeerGemEntry& a, const charinfo::PeerGemEntry& b) { return std::tie(a.id, a.name, a.category, a.level) == std::tie(b.id, b.name, b.category, b.level); },
		sol::meta_function::less_than, [](const charinfo::PeerGemEntry& a, const charinfo::PeerGemEntry& b) { return std::tie(a.id, a.name, a.category, a.level) < std::tie(b.id, b.name, b.category, b.level); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::PeerGemEntry& a, const charinfo::PeerGemEntry& b) { return std::tie(a.id, a.name, a.category, a.level) <= std::tie(b.id, b.name, b.category, b.level); });

	// CharinfoPeer: usertype bound directly to the underlying peer object.
	L.new_usertype<charinfo::CharinfoPeer>(
		"CharinfoPeer", sol::no_constructor,
		"Name", MakePeerFieldProperty(&charinfo::CharinfoPeer::name),
		"ID", MakePeerFieldProperty(&charinfo::CharinfoPeer::id),
		"Level", MakePeerFieldProperty(&charinfo::CharinfoPeer::level),
		"Height", MakePeerFieldProperty(&charinfo::CharinfoPeer::height),
		"PctHPs", MakePeerFieldProperty(&charinfo::CharinfoPeer::pct_hps),
		"PctMana", MakePeerFieldProperty(&charinfo::CharinfoPeer::pct_mana),
		"PctAggro", MakePeerFieldProperty(&charinfo::CharinfoPeer::pct_aggro),
		"TargetHP", MakePeerFieldProperty(&charinfo::CharinfoPeer::target_hp),
		"FreeBuffSlots", MakePeerFieldProperty(&charinfo::CharinfoPeer::free_buff_slots),
		"Detrimentals", MakePeerFieldProperty(&charinfo::CharinfoPeer::detrimentals),
		"CountPoison", MakePeerFieldProperty(&charinfo::CharinfoPeer::count_poison),
		"CountDisease", MakePeerFieldProperty(&charinfo::CharinfoPeer::count_disease),
		"CountCurse", MakePeerFieldProperty(&charinfo::CharinfoPeer::count_curse),
		"CountCorruption", MakePeerFieldProperty(&charinfo::CharinfoPeer::count_corruption),
		"PetHP", MakePeerFieldProperty(&charinfo::CharinfoPeer::pet_hp),
		"MaxEndurance", MakePeerFieldProperty(&charinfo::CharinfoPeer::max_endurance),
		"CurrentHP", MakePeerFieldProperty(&charinfo::CharinfoPeer::current_hp),
		"MaxHP", MakePeerFieldProperty(&charinfo::CharinfoPeer::max_hp),
		"CurrentMana", MakePeerFieldProperty(&charinfo::CharinfoPeer::current_mana),
		"MaxMana", MakePeerFieldProperty(&charinfo::CharinfoPeer::max_mana),
		"CurrentEndurance", MakePeerFieldProperty(&charinfo::CharinfoPeer::current_endurance),
		"PctEndurance", MakePeerFieldProperty(&charinfo::CharinfoPeer::pct_endurance),
		"PetID", MakePeerFieldProperty(&charinfo::CharinfoPeer::pet_id),
		"PetAffinity", MakePeerFieldProperty(&charinfo::CharinfoPeer::pet_affinity),
		"NoCure", MakePeerFieldProperty(&charinfo::CharinfoPeer::no_cure),
		"LifeDrain", MakePeerFieldProperty(&charinfo::CharinfoPeer::life_drain),
		"ManaDrain", MakePeerFieldProperty(&charinfo::CharinfoPeer::mana_drain),
		"EnduDrain", MakePeerFieldProperty(&charinfo::CharinfoPeer::endu_drain),
		"Version", MakePeerFieldProperty(&charinfo::CharinfoPeer::version),
		"CombatState", MakePeerFieldProperty(&charinfo::CharinfoPeer::combat_state),
		"CastingSpellID", MakePeerFieldProperty(&charinfo::CharinfoPeer::casting_spell_id),
		"Class", MakePeerFieldProperty(&charinfo::CharinfoPeer::class_info),
		"Target", MakePeerFieldProperty(&charinfo::CharinfoPeer::target),
		"Zone", MakePeerFieldProperty(&charinfo::CharinfoPeer::zone),
		"State", MakePeerTableProperty(&charinfo::CharinfoPeer::state),
		"BuffState", MakePeerTableProperty(&charinfo::CharinfoPeer::buff_state),
		"Buff", MakePeerTableProperty(&charinfo::CharinfoPeer::buff),
		"ShortBuff", MakePeerTableProperty(&charinfo::CharinfoPeer::short_buff),
		"PetBuff", MakePeerTableProperty(&charinfo::CharinfoPeer::pet_buff),
		"Gems", MakePeerTableProperty(&charinfo::CharinfoPeer::gems),
		"FreeInventory", MakePeerTableProperty(&charinfo::CharinfoPeer::free_inventory),
		"Experience", sol::property([](const charinfo::CharinfoPeer &peer, sol::this_state L) {
			if (peer.invalidated() || !peer.has_experience) return sol::make_object(L, sol::lua_nil);
			return sol::make_object(L, peer.experience); }),
		"MakeCamp", sol::property([](const charinfo::CharinfoPeer &peer, sol::this_state L) {
			if (peer.invalidated() || !peer.has_make_camp) return sol::make_object(L, sol::lua_nil);
			return sol::make_object(L, peer.make_camp); }),
		"Macro", sol::property([](const charinfo::CharinfoPeer &peer, sol::this_state L) {
			if (peer.invalidated() || !peer.has_macro) return sol::make_object(L, sol::lua_nil);
			return sol::make_object(L, peer.macro); }),
		"Lua", sol::property([](const charinfo::CharinfoPeer &peer, sol::this_state L) {
			if (peer.invalidated() || !peer.has_lua) return sol::make_object(L, sol::lua_nil);
			return sol::make_object(L, peer.lua); }),
		"Stacks", sol::overload(
			[](const charinfo::CharinfoPeer &peer, const std::string &spell) {
				return !peer.invalidated() && charinfo::StacksForPeer(peer, spell.c_str()); },
			[](const charinfo::CharinfoPeer &peer, const sol::object &spellArg) -> bool {
				if (peer.invalidated()) return false;
				sol::type t = spellArg.get_type();
				if (t == sol::type::string) return charinfo::StacksForPeer(peer, spellArg.as<std::string>().c_str());
				if (t == sol::type::number) return charinfo::StacksForPeer(peer, std::to_string(static_cast<int>(spellArg.as<double>())).c_str());
				return false; }),
		"StacksPet", sol::overload(
			[](const charinfo::CharinfoPeer &peer, const std::string &spell) {
				return !peer.invalidated() && charinfo::StacksPetForPeer(peer, spell.c_str()); },
			[](const charinfo::CharinfoPeer &peer, const sol::object &spellArg) -> bool {
				if (peer.invalidated()) return false;
				sol::type t = spellArg.get_type();
				if (t == sol::type::string) return charinfo::StacksPetForPeer(peer, spellArg.as<std::string>().c_str());
				if (t == sol::type::number) return charinfo::StacksPetForPeer(peer, std::to_string(static_cast<int>(spellArg.as<double>())).c_str());
				return false; }),
		"HasBuff", sol::overload(
			[](const charinfo::CharinfoPeer &peer, const std::string &spell) {
				return !peer.invalidated() && charinfo::HasBuffForPeer(peer, spell.c_str()); },
			[](const charinfo::CharinfoPeer &peer, const sol::object &spellArg) -> bool {
				if (peer.invalidated()) return false;
				sol::type t = spellArg.get_type();
				if (t == sol::type::string) return charinfo::HasBuffForPeer(peer, spellArg.as<std::string>().c_str());
				if (t == sol::type::number) return charinfo::HasBuffForPeer(peer, static_cast<int32_t>(spellArg.as<double>()));
				return false; }),
		"GetBuffDuration", sol::overload(
			[](const charinfo::CharinfoPeer &peer, const std::string &spell, sol::this_state L) -> sol::object {
				if (peer.invalidated()) return sol::make_object(L, sol::lua_nil);
				auto d = charinfo::GetBuffDurationForPeer(peer, spell.c_str());
				if (!d) return sol::make_object(L, sol::lua_nil);
				return sol::make_object(L, *d);
			},
			[](const charinfo::CharinfoPeer &peer, const sol::object &spellArg, sol::this_state L) -> sol::object {
				if (peer.invalidated()) return sol::make_object(L, sol::lua_nil);
				std::optional<int32_t> d;
				sol::type t = spellArg.get_type();
				if (t == sol::type::string)
					d = charinfo::GetBuffDurationForPeer(peer, spellArg.as<std::string>().c_str());
				else if (t == sol::type::number)
					d = charinfo::GetBuffDurationForPeer(peer, static_cast<int32_t>(spellArg.as<double>()));
				if (!d) return sol::make_object(L, sol::lua_nil);
				return sol::make_object(L, *d);
			}),
		"HasPetBuff", sol::overload(
			[](const charinfo::CharinfoPeer &peer, const std::string &spell) {
				return !peer.invalidated() && charinfo::HasPetBuffForPeer(peer, spell.c_str()); },
			[](const charinfo::CharinfoPeer &peer, const sol::object &spellArg) -> bool {
				if (peer.invalidated()) return false;
				sol::type t = spellArg.get_type();
				if (t == sol::type::string) return charinfo::HasPetBuffForPeer(peer, spellArg.as<std::string>().c_str());
				if (t == sol::type::number) return charinfo::HasPetBuffForPeer(peer, static_cast<int32_t>(spellArg.as<double>()));
				return false; }),
		"GetPetBuffDuration", sol::overload(
			[](const charinfo::CharinfoPeer &peer, const std::string &spell, sol::this_state L) -> sol::object {
				if (peer.invalidated()) return sol::make_object(L, sol::lua_nil);
				auto d = charinfo::GetPetBuffDurationForPeer(peer, spell.c_str());
				if (!d) return sol::make_object(L, sol::lua_nil);
				return sol::make_object(L, *d);
			},
			[](const charinfo::CharinfoPeer &peer, const sol::object &spellArg, sol::this_state L) -> sol::object {
				if (peer.invalidated()) return sol::make_object(L, sol::lua_nil);
				std::optional<int32_t> d;
				sol::type t = spellArg.get_type();
				if (t == sol::type::string)
					d = charinfo::GetPetBuffDurationForPeer(peer, spellArg.as<std::string>().c_str());
				else if (t == sol::type::number)
					d = charinfo::GetPetBuffDurationForPeer(peer, static_cast<int32_t>(spellArg.as<double>()));
				if (!d) return sol::make_object(L, sol::lua_nil);
				return sol::make_object(L, *d);
			}),
		sol::meta_function::to_string, [](const charinfo::CharinfoPeer &peer) {
			if (peer.invalidated()) return std::string("(invalidated peer)");
			return std::string("CharinfoPeer(") + peer.name + ")"; },
		sol::meta_function::equal_to, [](const charinfo::CharinfoPeer& a, const charinfo::CharinfoPeer& b) { return &a == &b; },
		sol::meta_function::less_than, [](const charinfo::CharinfoPeer& a, const charinfo::CharinfoPeer& b) {
			return std::less<const charinfo::CharinfoPeer*>()(&a, &b); },
		sol::meta_function::less_than_or_equal_to, [](const charinfo::CharinfoPeer& a, const charinfo::CharinfoPeer& b) {
			return !std::less<const charinfo::CharinfoPeer*>()(&b, &a); });
}

} // namespace

namespace {

std::vector<std::string> ReadStringArray(const sol::table& t, const char* key)
{
	std::vector<std::string> out;
	sol::object obj = t[key];
	if (!obj.is<sol::table>())
		return out;
	sol::table arr = obj.as<sol::table>();
	for (auto& kv : arr) {
		if (kv.second.is<std::string>())
			out.push_back(kv.second.as<std::string>());
	}
	return out;
}

std::vector<int32_t> ReadIntArray(const sol::table& t, const char* key)
{
	std::vector<int32_t> out;
	sol::object obj = t[key];
	if (!obj.is<sol::table>())
		return out;
	sol::table arr = obj.as<sol::table>();
	for (auto& kv : arr) {
		if (kv.second.is<double>())
			out.push_back(static_cast<int32_t>(kv.second.as<double>()));
		else if (kv.second.is<int>())
			out.push_back(kv.second.as<int>());
	}
	return out;
}

int32_t ReadInt(const sol::table& t, const char* key, int32_t def = 0)
{
	sol::object obj = t[key];
	if (obj.is<double>())
		return static_cast<int32_t>(obj.as<double>());
	if (obj.is<int>())
		return obj.as<int>();
	return def;
}

float ReadFloat(const sol::table& t, const char* key, float def = 0.f)
{
	sol::object obj = t[key];
	if (obj.is<double>())
		return static_cast<float>(obj.as<double>());
	if (obj.is<int>())
		return static_cast<float>(obj.as<int>());
	return def;
}

std::string ReadString(const sol::table& t, const char* key)
{
	sol::object obj = t[key];
	if (obj.is<std::string>())
		return obj.as<std::string>();
	return {};
}

bool ParseHealParams(const sol::table& t, charinfo::HealWatcherParams* out)
{
	if (!out) return false;
	out->spellId = ReadInt(t, "spellId");
	if (!charinfo::ParseWatcherScope(ReadString(t, "scope"), &out->scope))
		return false;
	out->minHp = ReadInt(t, "minHp", 0);
	out->maxHp = ReadInt(t, "maxHp", 100);
	out->classes = ReadStringArray(t, "classes");
	out->names = ReadStringArray(t, "names");
	return out->spellId > 0;
}

bool ParseBuffParams(const sol::table& t, charinfo::BuffWatcherParams* out)
{
	if (!out) return false;
	out->spellId = ReadInt(t, "spellId");
	if (!charinfo::ParseWatcherScope(ReadString(t, "scope"), &out->scope))
		return false;
	out->classes = ReadStringArray(t, "classes");
	out->names = ReadStringArray(t, "names");
	out->equivIds = ReadIntArray(t, "equivIds");
	out->height = ReadFloat(t, "height", 0.f);
	return out->spellId > 0;
}

bool ParseCureParams(const sol::table& t, charinfo::CureWatcherParams* out)
{
	if (!out) return false;
	out->spellId = ReadInt(t, "spellId");
	if (!charinfo::ParseWatcherScope(ReadString(t, "scope"), &out->scope))
		return false;
	if (!charinfo::ParseCureType(ReadString(t, "cureType"), &out->cureType))
		return false;
	out->classes = ReadStringArray(t, "classes");
	out->names = ReadStringArray(t, "names");
	return out->spellId > 0;
}

} // namespace

PLUGIN_API bool CreateLuaModule(sol::this_state s, sol::object& out_module)
{
	sol::state_view L(s);
	RegisterCharInfoUsertypes(L);

	sol::table module = L.create_table();

	module["GetInfo"] = [](sol::this_state L, const std::string &name) -> sol::object
	{
		auto it = charinfo::GetPeers().find(name);
		if (it == charinfo::GetPeers().end())
			return sol::lua_nil;
		return sol::make_object(L, it->second);
	};

	module["GetPeers"] = [](sol::this_state L)
	{
		sol::state_view sv(L);
		std::vector<std::string> names;
		for (const auto &p : charinfo::GetPeers())
			names.push_back(p.first);
		std::sort(names.begin(), names.end());
		sol::table arr = sv.create_table();
		for (size_t i = 0; i < names.size(); i++)
			arr[i + 1] = names[i];
		return sol::make_object(L, arr);
	};

	module["GetPeerCnt"] = []()
	{
		return static_cast<int>(charinfo::GetPeers().size());
	};

	module["GetInjuredPeers"] = [](sol::this_state L)
	{
		sol::state_view sv(L);
		const auto names = charinfo::GetInjuredPeerNames();
		sol::table arr = sv.create_table();
		for (size_t i = 0; i < names.size(); i++)
			arr[i + 1] = names[i];
		return sol::make_object(L, arr);
	};

	module["RegisterHealWatcher"] = [](sol::table t) {
		charinfo::HealWatcherParams p;
		if (!ParseHealParams(t, &p))
			return false;
		return charinfo::RegisterHealWatcher(p);
	};
	module["DeregisterHealWatcher"] = [](sol::table t) {
		charinfo::HealWatcherParams p;
		if (!ParseHealParams(t, &p))
			return false;
		return charinfo::DeregisterHealWatcher(p);
	};
	module["RegisterBuffWatcher"] = [](sol::table t) {
		charinfo::BuffWatcherParams p;
		if (!ParseBuffParams(t, &p))
			return false;
		return charinfo::RegisterBuffWatcher(p);
	};
	module["DeregisterBuffWatcher"] = [](sol::table t) {
		charinfo::BuffWatcherParams p;
		if (!ParseBuffParams(t, &p))
			return false;
		return charinfo::DeregisterBuffWatcher(p);
	};
	module["RegisterCureWatcher"] = [](sol::table t) {
		charinfo::CureWatcherParams p;
		if (!ParseCureParams(t, &p))
			return false;
		return charinfo::RegisterCureWatcher(p);
	};
	module["DeregisterCureWatcher"] = [](sol::table t) {
		charinfo::CureWatcherParams p;
		if (!ParseCureParams(t, &p))
			return false;
		return charinfo::DeregisterCureWatcher(p);
	};

	module["GetWatchList"] = [](sol::this_state L, const std::string& kindStr, const std::string& scopeStr, sol::object spellObj) -> sol::object {
		charinfo::WatcherKind kind;
		charinfo::WatcherScope scope;
		if (!charinfo::ParseWatcherKind(kindStr, &kind) || !charinfo::ParseWatcherScope(scopeStr, &scope))
			return sol::lua_nil;
		int32_t spellId = 0;
		if (spellObj.is<double>())
			spellId = static_cast<int32_t>(spellObj.as<double>());
		else if (spellObj.is<int>())
			spellId = spellObj.as<int>();
		else
			return sol::lua_nil;
		sol::state_view sv(L);
		const auto ids = charinfo::GetWatchList(kind, scope, spellId);
		sol::table arr = sv.create_table();
		for (size_t i = 0; i < ids.size(); i++)
			arr[i + 1] = ids[i];
		return sol::make_object(L, arr);
	};

	module["GetWatchCount"] = [](const std::string& kindStr, const std::string& scopeStr, sol::object spellObj) {
		charinfo::WatcherKind kind;
		charinfo::WatcherScope scope;
		if (!charinfo::ParseWatcherKind(kindStr, &kind) || !charinfo::ParseWatcherScope(scopeStr, &scope))
			return 0;
		int32_t spellId = 0;
		if (spellObj.is<double>())
			spellId = static_cast<int32_t>(spellObj.as<double>());
		else if (spellObj.is<int>())
			spellId = spellObj.as<int>();
		else
			return 0;
		return charinfo::GetWatchCount(kind, scope, spellId);
	};

	module["ClearWatchers"] = sol::overload(
		[]() { charinfo::ClearWatchers(); },
		[](const std::string& kindStr) {
			charinfo::WatcherKind kind;
			if (charinfo::ParseWatcherKind(kindStr, &kind))
				charinfo::ClearWatchers(kind);
		});

	// Callable: charinfo(name) == GetInfo(name).
	module[sol::metatable_key] = L.create_table_with(
		sol::meta_function::call, [](sol::this_state L, sol::variadic_args args) -> sol::object
		{
			if (args.size() < 2)
				return sol::lua_nil;
			sol::table self = args.get<sol::table>(0);
			std::string name = args.get<std::string>(1);
			return self["GetInfo"].get<sol::function>()(name); });

	out_module = sol::make_object(L, module);
	return true;
}
