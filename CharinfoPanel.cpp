/*
 * ImGui settings panel for MQCharinfo: plugins/Charinfo.
 * Tabs: Peers (collapsible peer list) and Watches (configured HEAL/BUFF/CURE watchers).
 */

#include "CharinfoPanel.h"
#include "Charinfo.h"
#include "CharinfoPeer.h"
#include "Watchers.h"
#include "mq/Plugin.h"

#include <eqlib/game/Spells.h>

#include <imgui.h>

#include <algorithm>
#include <string>
#include <vector>

namespace {

using PeerMap = charinfo::PeerMap;

static void DrawPeerData(const charinfo::CharinfoPeer& peer)
{
	// Scalars (key names match LuaModule.cpp)
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("Name");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%s", peer.name.c_str());

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("ID");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.id);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("Level");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.level);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("Height");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%.3f", peer.height);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PctHPs");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.pct_hps);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PctMana");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.pct_mana);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PctAggro");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.pct_aggro);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("TargetHP");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.target_hp);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("FreeBuffSlots");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.free_buff_slots);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("Detrimentals");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.detrimentals);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CountPoison");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.count_poison);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CountDisease");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.count_disease);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CountCurse");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.count_curse);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CountCorruption");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.count_corruption);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PetHP");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.pet_hp);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("MaxEndurance");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.max_endurance);

	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CurrentHP");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.current_hp);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("MaxHP");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.max_hp);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CurrentMana");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.current_mana);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("MaxMana");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.max_mana);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CurrentEndurance");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.current_endurance);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PctEndurance");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.pct_endurance);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PetID");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.pet_id);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("PetAffinity");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%s", peer.pet_affinity ? "true" : "false");
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("Version");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%.2f", peer.version);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CombatState");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.combat_state);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("CastingSpellID");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%d", peer.casting_spell_id);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("NoCure");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%lld", (long long)peer.no_cure);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("LifeDrain");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%lld", (long long)peer.life_drain);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("ManaDrain");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%lld", (long long)peer.mana_drain);
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	ImGui::Text("EnduDrain");
	ImGui::TableSetColumnIndex(1);
	ImGui::Text("%lld", (long long)peer.endu_drain);

	// Class
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("Class", ImGuiTreeNodeFlags_SpanFullWidth)) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Name");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%s", peer.class_info.name.c_str());
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("ShortName");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%s", peer.class_info.short_name.c_str());
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("ID");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%d", peer.class_info.id);
		ImGui::TreePop();
	}

	// Target
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("Target", ImGuiTreeNodeFlags_SpanFullWidth)) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Name");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%s", peer.target.name.c_str());
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("ID");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%d", peer.target.id);
		ImGui::TreePop();
	}

	// Zone
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("Zone", ImGuiTreeNodeFlags_SpanFullWidth)) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Name");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%s", peer.zone.name.c_str());
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("ShortName");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%s", peer.zone.short_name.c_str());
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("ID");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%d", peer.zone.id);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("InstanceID");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%d", peer.zone.instance_id);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("X");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%.2f", peer.zone.x);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Y");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%.2f", peer.zone.y);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Z");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%.2f", peer.zone.z);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Heading");
		ImGui::TableSetColumnIndex(1);
		ImGui::Text("%.2f", peer.zone.heading);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("Distance");
		ImGui::TableSetColumnIndex(1);
		if (peer.zone.distance >= 0)
			ImGui::Text("%.1f", peer.zone.distance);
		else
			ImGui::TextUnformatted("—");
		ImGui::TreePop();
	}

	// State (same as Lua State[])
	{
		std::string stateDisplay;
		for (const auto& s : peer.state) {
			if (!stateDisplay.empty()) stateDisplay += ", ";
			stateDisplay += s;
		}
		if (stateDisplay.empty()) stateDisplay = "(none)";
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("State");
		ImGui::TableSetColumnIndex(1);
		ImGui::TextUnformatted(stateDisplay.c_str());
	}

	// BuffState (same as Lua BuffState[])
	{
		std::string buffDisplay;
		for (const auto& s : peer.buff_state) {
			if (!buffDisplay.empty()) buffDisplay += ", ";
			buffDisplay += s;
		}
		if (buffDisplay.empty()) buffDisplay = "(none)";
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		ImGui::Text("BuffState");
		ImGui::TableSetColumnIndex(1);
		ImGui::TextUnformatted(buffDisplay.c_str());
	}

	// Experience
	if (peer.has_experience) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (ImGui::TreeNodeEx("Experience", ImGuiTreeNodeFlags_SpanFullWidth)) {
			const auto& ex = peer.experience;
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("PctExp"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.3f", ex.pct_exp);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("PctAAExp"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.3f", ex.pct_aa_exp);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("PctGroupLeaderExp"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.3f", ex.pct_group_leader_exp);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("TotalAA"); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", ex.total_aa);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("AASpent"); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", ex.aa_spent);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("AAUnused"); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", ex.aa_unused);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("AAAssigned"); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", ex.aa_assigned);
			ImGui::TreePop();
		}
	}

	// MakeCamp
	if (peer.has_make_camp) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (ImGui::TreeNodeEx("MakeCamp", ImGuiTreeNodeFlags_SpanFullWidth)) {
			const auto& mc = peer.make_camp;
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("Status"); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", mc.status);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("X"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f", mc.x);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("Y"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f", mc.y);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("Radius"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f", mc.radius);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("Distance"); ImGui::TableSetColumnIndex(1); ImGui::Text("%.2f", mc.distance);
			ImGui::TreePop();
		}
	}

	// Macro
	if (peer.has_macro) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (ImGui::TreeNodeEx("Macro", ImGuiTreeNodeFlags_SpanFullWidth)) {
			const auto& mac = peer.macro;
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("MacroState"); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", mac.macro_state);
			ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("MacroName"); ImGui::TableSetColumnIndex(1); ImGui::Text("%s", mac.macro_name.c_str());
			ImGui::TreePop();
		}
	}

	// Lua
	if (peer.has_lua) {
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (ImGui::TreeNodeEx("Lua", ImGuiTreeNodeFlags_SpanFullWidth)) {
			const auto& lua = peer.lua;
			if (ImGui::TreeNodeEx("Scripts", ImGuiTreeNodeFlags_SpanFullWidth)) {
				for (size_t i = 0; i < lua.scripts.size(); ++i) {
					const auto& script = lua.scripts[i];

					std::string argsDisplay;
					for (size_t argIdx = 0; argIdx < script.arguments.size(); ++argIdx) {
						if (!argsDisplay.empty()) argsDisplay += ", ";
						argsDisplay += script.arguments[argIdx];
					}
					if (argsDisplay.empty())
						argsDisplay = "(none)";

					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("[%zu] PID", i + 1); ImGui::TableSetColumnIndex(1); ImGui::Text("%d", script.pid);
					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("[%zu] Name", i + 1); ImGui::TableSetColumnIndex(1); ImGui::Text("%s", script.name.c_str());
					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("[%zu] Path", i + 1); ImGui::TableSetColumnIndex(1); ImGui::Text("%s", script.path.c_str());
					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("[%zu] Status", i + 1); ImGui::TableSetColumnIndex(1); ImGui::Text("%s", script.status.c_str());
					ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::Text("[%zu] Arguments", i + 1); ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(argsDisplay.c_str());
				}
				ImGui::TreePop();
			}
			ImGui::TreePop();
		}
	}

	// Gems
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("Gems", ImGuiTreeNodeFlags_SpanFullWidth)) {
		for (size_t i = 0; i < peer.gems.size(); ++i) {
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu]", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d %s", peer.gems[i].id, peer.gems[i].name.c_str());
		}
		ImGui::TreePop();
	}

	// FreeInventory
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("FreeInventory", ImGuiTreeNodeFlags_SpanFullWidth)) {
		for (size_t i = 0; i < peer.free_inventory.size(); ++i) {
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("Size %zu", i);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", peer.free_inventory[i]);
		}
		ImGui::TreePop();
	}

	// Buff
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("Buff", ImGuiTreeNodeFlags_SpanFullWidth)) {
		for (size_t i = 0; i < peer.buff.size(); ++i) {
			const auto& entry = peer.buff[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Duration", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.duration);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell Name", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", entry.spell.name.c_str());
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell ID", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.spell.id);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell Category", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.spell.category);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell Level", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.spell.level);
		}
		ImGui::TreePop();
	}

	// ShortBuff
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("ShortBuff", ImGuiTreeNodeFlags_SpanFullWidth)) {
		for (size_t i = 0; i < peer.short_buff.size(); ++i) {
			const auto& entry = peer.short_buff[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Duration", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.duration);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell Name", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", entry.spell.name.c_str());
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell ID", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.spell.id);
		}
		ImGui::TreePop();
	}

	// PetBuff
	ImGui::TableNextRow();
	ImGui::TableSetColumnIndex(0);
	if (ImGui::TreeNodeEx("PetBuff", ImGuiTreeNodeFlags_SpanFullWidth)) {
		for (size_t i = 0; i < peer.pet_buff.size(); ++i) {
			const auto& entry = peer.pet_buff[i];
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Duration", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.duration);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell Name", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%s", entry.spell.name.c_str());
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			ImGui::Text("[%zu] Spell ID", i + 1);
			ImGui::TableSetColumnIndex(1);
			ImGui::Text("%d", entry.spell.id);
		}
		ImGui::TreePop();
	}
}

static std::string JoinStrings(const std::vector<std::string>& items)
{
	if (items.empty())
		return "(any)";
	std::string out;
	for (size_t i = 0; i < items.size(); ++i) {
		if (i) out += ", ";
		out += items[i];
	}
	return out;
}

static std::string JoinInts(const std::vector<int32_t>& items)
{
	if (items.empty())
		return "(none)";
	std::string out;
	for (size_t i = 0; i < items.size(); ++i) {
		if (i) out += ", ";
		out += std::to_string(items[i]);
	}
	return out;
}

static std::string SpellLabel(int32_t spellId)
{
	if (spellId <= 0)
		return "Spell ?";
	EQ_Spell* sp = GetSpellByID(spellId);
	if (sp && sp->Name[0])
		return std::string("Spell ") + std::to_string(spellId) + " (" + sp->Name + ")";
	return std::string("Spell ") + std::to_string(spellId);
}

static void DrawHealCriteria(const charinfo::HealWatcherParams& p)
{
	ImGui::Text("minHp=%d  maxHp=%d", p.minHp, p.maxHp);
	if (p.isHot)
		ImGui::Text("HoT (SPA 100): skip if spellId on Buff/ShortBuff");
	ImGui::Text("classes: %s", JoinStrings(p.classes).c_str());
	if (p.scope == charinfo::WatcherScope::List)
		ImGui::Text("names: %s", JoinStrings(p.names).c_str());
}

static void DrawBuffCriteria(const charinfo::BuffWatcherParams& p)
{
	ImGui::Text("classes: %s", JoinStrings(p.classes).c_str());
	ImGui::Text("equivIds: %s", JoinInts(p.equivIds).c_str());
	if (p.height > 0.f)
		ImGui::Text("height > %.3f", p.height);
	if (p.scope == charinfo::WatcherScope::List)
		ImGui::Text("names: %s", JoinStrings(p.names).c_str());
}

static void DrawCureCriteria(const charinfo::CureWatcherParams& p)
{
	ImGui::Text("cureType: %s", charinfo::CureTypeToString(p.cureType));
	ImGui::Text("classes: %s", JoinStrings(p.classes).c_str());
	if (p.scope == charinfo::WatcherScope::List)
		ImGui::Text("names: %s", JoinStrings(p.names).c_str());
}

static void DrawWatchListPeers(charinfo::WatcherKind kind, charinfo::WatcherScope scope, int32_t spellId)
{
	const auto ids = charinfo::GetWatchList(kind, scope, spellId);
	if (ids.empty()) {
		ImGui::TextDisabled("GetWatchList: (empty)");
		return;
	}
	ImGui::Text("GetWatchList (%zu spawn IDs):", ids.size());
	const auto& peers = charinfo::GetPeers();
	for (int32_t id : ids) {
		std::string name;
		for (const auto& kv : peers) {
			if (kv.second && kv.second->id == id) {
				name = kv.first;
				break;
			}
		}
		if (!name.empty())
			ImGui::BulletText("%s  (ID %d)", name.c_str(), id);
		else
			ImGui::BulletText("ID %d", id);
	}
}

template <typename InfoT, typename DrawCriteriaFn>
static void DrawWatchersByKindScope(
	charinfo::WatcherKind kind,
	const char* kindLabel,
	const std::vector<InfoT>& watchers,
	DrawCriteriaFn drawCriteria)
{
	if (watchers.empty())
		return;

	ImGui::SetNextItemOpen(false, ImGuiCond_FirstUseEver);
	if (!ImGui::TreeNodeEx(kindLabel, ImGuiTreeNodeFlags_SpanFullWidth))
		return;

	using Scope = charinfo::WatcherScope;
	const Scope scopes[] = { Scope::List, Scope::InGroup, Scope::GrpAgg, Scope::All, Scope::Pet };
	for (Scope scope : scopes) {
		std::vector<const InfoT*> inScope;
		for (const auto& w : watchers) {
			if (w.params.scope == scope)
				inScope.push_back(&w);
		}
		if (inScope.empty())
			continue;

		const char* scopeLabel = charinfo::WatcherScopeToString(scope);
		ImGui::SetNextItemOpen(false, ImGuiCond_FirstUseEver);
		if (!ImGui::TreeNodeEx(scopeLabel, ImGuiTreeNodeFlags_SpanFullWidth))
			continue;

		std::vector<int32_t> spellIds;
		for (const auto* w : inScope) {
			if (std::find(spellIds.begin(), spellIds.end(), w->params.spellId) == spellIds.end())
				spellIds.push_back(w->params.spellId);
		}
		std::sort(spellIds.begin(), spellIds.end());

		for (int32_t spellId : spellIds) {
			std::string spellNode = SpellLabel(spellId);
			ImGui::SetNextItemOpen(false, ImGuiCond_FirstUseEver);
			if (!ImGui::TreeNodeEx(spellNode.c_str(), ImGuiTreeNodeFlags_SpanFullWidth))
				continue;

			ImGui::Text("Configured criteria:");
			int critIdx = 0;
			for (const auto* w : inScope) {
				if (w->params.spellId != spellId)
					continue;
				++critIdx;
				ImGui::Separator();
				ImGui::Text("Watcher #%d", critIdx);
				drawCriteria(w->params);
			}
			ImGui::Separator();
			DrawWatchListPeers(kind, scope, spellId);

			ImGui::TreePop();
		}
		ImGui::TreePop();
	}
	ImGui::TreePop();
}

static void DrawPeersTab()
{
	std::vector<std::string> names;
	const PeerMap& peers = charinfo::GetPeers();
	names.reserve(peers.size());
	for (const auto& p : peers)
		names.push_back(p.first);

	ImGui::Text("Peer count: %zu", names.size());
	ImGui::Separator();

	if (names.empty()) {
		ImGui::Text("No peers (no character data received yet).");
		return;
	}

	std::sort(names.begin(), names.end());

	const ImGuiTableFlags tableFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter
		| ImGuiTableFlags_BordersV | ImGuiTableFlags_Resizable | ImGuiTableFlags_SizingStretchSame;

	for (const std::string& name : names) {
		auto it = peers.find(name);
		if (it == peers.end())
			continue;
		const std::shared_ptr<charinfo::CharinfoPeer>& peerPtr = it->second;
		if (!peerPtr || peerPtr->invalidated())
			continue;
		ImGui::SetNextItemOpen(false, ImGuiCond_FirstUseEver);
		if (ImGui::TreeNodeEx(name.c_str(), ImGuiTreeNodeFlags_SpanFullWidth)) {
			std::string tableId = "peers_table_" + name;
			if (ImGui::BeginTable(tableId.c_str(), 2, tableFlags, ImVec2(-1, 0))) {
				ImGui::TableSetupScrollFreeze(0, 1);
				ImGui::TableSetupColumn("Key", ImGuiTableColumnFlags_None, 0.4f);
				ImGui::TableSetupColumn("Value", ImGuiTableColumnFlags_None, 0.6f);
				ImGui::TableHeadersRow();
				DrawPeerData(*peerPtr);
				ImGui::EndTable();
			}
			ImGui::TreePop();
		}
	}
}

static void DrawWatchesTab()
{
	const auto heals = charinfo::ListHealWatchers();
	const auto buffs = charinfo::ListBuffWatchers();
	const auto cures = charinfo::ListCureWatchers();
	const size_t total = heals.size() + buffs.size() + cures.size();

	ImGui::Text("Configured watchers: %zu", total);
	ImGui::Separator();

	if (total == 0) {
		ImGui::Text("No watchers registered.");
		return;
	}

	auto drawHeal = [](const charinfo::HealWatcherParams& p) { DrawHealCriteria(p); };
	auto drawBuff = [](const charinfo::BuffWatcherParams& p) { DrawBuffCriteria(p); };
	auto drawCure = [](const charinfo::CureWatcherParams& p) { DrawCureCriteria(p); };

	DrawWatchersByKindScope(charinfo::WatcherKind::Heal, "HEAL", heals, drawHeal);
	DrawWatchersByKindScope(charinfo::WatcherKind::Buff, "BUFF", buffs, drawBuff);
	DrawWatchersByKindScope(charinfo::WatcherKind::Cure, "CURE", cures, drawCure);
}

} // namespace

void DrawCharinfoPanel()
{
	if (ImGui::BeginTabBar("charinfo_tabs")) {
		if (ImGui::BeginTabItem("Peers")) {
			DrawPeersTab();
			ImGui::EndTabItem();
		}
		if (ImGui::BeginTabItem("Watches")) {
			DrawWatchesTab();
			ImGui::EndTabItem();
		}
		ImGui::EndTabBar();
	}
}
