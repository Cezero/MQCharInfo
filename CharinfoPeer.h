#pragma once

#include "charinfo.pb.h"
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace charinfo {

// Lua-shaped types: match the exact structure exposed to Lua (peer.Buff[i].Spell, peer.Zone.Distance, etc.).

struct PeerSpellInfo {
	std::string name;
	int32_t id = 0;
	int32_t category = 0;
	int32_t level = 0;
};

struct PeerBuffEntry {
	PeerSpellInfo spell;
	int32_t duration = -1;
};

struct PeerClassInfo {
	std::string name;
	std::string short_name;
	int32_t id = 0;
};

struct PeerTargetInfo {
	std::string name;
	int32_t id = 0;
};

struct PeerZoneInfo {
	std::string name;
	std::string short_name;
	int32_t id = 0;
	int32_t instance_id = 0;
	float x = 0, y = 0, z = 0, heading = 0;
	// Client-side distance when in same zone; negative = nil in Lua.
	double distance = -1.0;
};

struct PeerExperienceInfo {
	float pct_exp = 0;
	float pct_aa_exp = 0;
	float pct_group_leader_exp = 0;
	int32_t total_aa = 0;
	int32_t aa_spent = 0;
	int32_t aa_unused = 0;
	int32_t aa_assigned = 0;
};

struct PeerMakeCampInfo {
	int32_t status = 0;
	float x = 0, y = 0, radius = 0, distance = 0;
};

struct PeerMacroInfo {
	int32_t macro_state = 0;
	std::string macro_name;
};

struct PeerLuaScriptInfo {
	int32_t pid = 0;
	std::string name;
	std::string path;
	std::string status;
	std::vector<std::string> arguments;
};

struct PeerLuaInfo {
	std::vector<PeerLuaScriptInfo> scripts;
};

// Gems: each entry is ID + resolved Name, Category, Level (for Lua Gems[i].Name etc.).
struct PeerGemEntry {
	int32_t id = 0;
	std::string name;
	int32_t category = 0;
	int32_t level = 0;
};

class CharinfoPeer {
public:
	bool invalidated() const { return m_invalidated; }
	void set_invalidated(bool v) { m_invalidated = v; }

	// Scalars
	std::string name;
	int32_t id = 0;
	int32_t level = 0;
	int32_t pct_hps = 0;
	int32_t pct_mana = 0;
	int32_t target_hp = 0;
	int32_t free_buff_slots = 0;
	int32_t detrimentals = 0;
	int32_t count_poison = 0, count_disease = 0, count_curse = 0, count_corruption = 0;
	int32_t pet_hp = 0;
	int32_t max_endurance = 0;
	int64_t current_hp = 0, max_hp = 0;
	int32_t current_mana = 0, max_mana = 0;
	int32_t current_endurance = 0, pct_endurance = 0;
	int32_t pet_id = 0;
	bool pet_affinity = false;
	int64_t no_cure = 0, life_drain = 0, mana_drain = 0, endu_drain = 0;
	uint32_t state_bits = 0, detr_state_bits = 0, bene_state_bits = 0;
	int32_t casting_spell_id = 0;
	int32_t combat_state = 0;
	float version = 0;
	float height = 0; // AvatarHeight; matches Spawn.Height
	int32_t pct_aggro = 0; // same as Me.PctAggro

	// Nested
	PeerClassInfo class_info;
	PeerTargetInfo target;
	PeerZoneInfo zone;
	std::vector<PeerBuffEntry> buff;
	std::vector<PeerBuffEntry> short_buff;
	std::vector<PeerBuffEntry> pet_buff;
	std::vector<std::string> state;
	std::vector<std::string> buff_state;
	std::vector<PeerGemEntry> gems;
	std::vector<int32_t> free_inventory;
	bool has_experience = false;
	PeerExperienceInfo experience;
	bool has_make_camp = false;
	PeerMakeCampInfo make_camp;
	bool has_macro = false;
	PeerMacroInfo macro;
	bool has_lua = false;
	PeerLuaInfo lua;

	// Receiver-side indexes (not exposed as Lua fields). Buff then ShortBuff; Buff wins on ID collision.
	std::unordered_map<int32_t, int32_t> buff_duration_by_id;
	std::unordered_map<int32_t, int32_t> pet_buff_duration_by_id;

private:
	bool m_invalidated = false;
};

// Build CharinfoPeer from a full Publish (includes Zone.Distance when in same zone).
CharinfoPeer FromPublish(const mq::proto::charinfo::CharinfoPublish& pub);

// Apply a single FieldUpdate to an existing CharinfoPeer. Recomputes Zone.Distance when zone is updated.
bool ApplyFieldUpdate(const mq::proto::charinfo::FieldUpdate& update, CharinfoPeer* peer);

// Rebuild spellId→duration maps from buff / short_buff / pet_buff vectors.
void RebuildBuffDurationIndexes(CharinfoPeer& peer);

// Stacks / StacksPet using CharinfoPeer data.
bool StacksForPeer(const CharinfoPeer& peer, const char* spellNameOrId);
bool StacksPetForPeer(const CharinfoPeer& peer, const char* spellNameOrId);
// Like StacksPetForPeer, but ignore stack conflicts with spell IDs in ignoreIds (refresh path).
bool StacksPetForPeerIgnoring(const CharinfoPeer& peer, int32_t spellId, const std::unordered_set<int32_t>& ignoreIds);
// Like StacksForPeer, but ignore stack conflicts with spell IDs in ignoreIds (refresh path).
bool StacksForPeerIgnoring(const CharinfoPeer& peer, int32_t spellId, const std::unordered_set<int32_t>& ignoreIds);

// HasBuff / GetBuffDuration (O(1) via indexes). Resolve string via GetSpellByName like Stacks.
bool HasBuffForPeer(const CharinfoPeer& peer, int32_t spellId);
bool HasBuffForPeer(const CharinfoPeer& peer, const char* spellNameOrId);
std::optional<int32_t> GetBuffDurationForPeer(const CharinfoPeer& peer, int32_t spellId);
std::optional<int32_t> GetBuffDurationForPeer(const CharinfoPeer& peer, const char* spellNameOrId);

bool HasPetBuffForPeer(const CharinfoPeer& peer, int32_t spellId);
bool HasPetBuffForPeer(const CharinfoPeer& peer, const char* spellNameOrId);
std::optional<int32_t> GetPetBuffDurationForPeer(const CharinfoPeer& peer, int32_t spellId);
std::optional<int32_t> GetPetBuffDurationForPeer(const CharinfoPeer& peer, const char* spellNameOrId);

// Injured peers index (PctHPs < 100).
void SyncInjuredPeer(const std::string& name, int32_t pctHps);
void RemoveInjuredPeer(const std::string& name);
std::vector<std::string> GetInjuredPeerNames();

} // namespace charinfo
