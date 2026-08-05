/*
 * MQCharinfo - Heal/Buff/Cure watcher registry and same-zone peer indexes.
 */

#include "Watchers.h"
#include "Charinfo.h"
#include "CharinfoPeer.h"
#include "mq/Plugin.h"
#include <mq/base/String.h>

#include <eqlib/game/Constants.h>
#include <eqlib/game/PcClient.h>
#include <eqlib/game/Spells.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace charinfo {

namespace {

constexpr int32_t kBuffRefreshMs = 20000;

std::string ToLower(std::string s)
{
	for (char& c : s)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return s;
}

std::string ToUpper(std::string s)
{
	for (char& c : s)
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	return s;
}

void NormalizeClassList(std::vector<std::string>& classes)
{
	for (auto& c : classes)
		c = ToUpper(c);
	std::sort(classes.begin(), classes.end());
	classes.erase(std::unique(classes.begin(), classes.end()), classes.end());
}

void NormalizeNameList(std::vector<std::string>& names)
{
	std::string self;
	if (pLocalPlayer)
		self = ToLower(pLocalPlayer->DisplayedName);

	std::vector<std::string> out;
	out.reserve(names.size());
	for (auto& n : names) {
		std::string trimmed = n;
		mq::trim(trimmed);
		if (trimmed.empty())
			continue;
		std::string lower = ToLower(trimmed);
		if (!self.empty() && lower == self)
			continue;
		out.push_back(std::move(trimmed));
	}
	std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
		return ToLower(a) < ToLower(b);
	});
	out.erase(std::unique(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
		return ToLower(a) == ToLower(b);
	}), out.end());
	names = std::move(out);
}

void NormalizeEquivIds(std::vector<int32_t>& ids)
{
	ids.erase(std::remove_if(ids.begin(), ids.end(), [](int32_t id) { return id <= 0; }), ids.end());
	std::sort(ids.begin(), ids.end());
	ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
}

std::string LocalZoneShortName()
{
	if (pZoneInfo && pZoneInfo->ShortName[0])
		return std::string(pZoneInfo->ShortName);
	return {};
}

std::string LocalCharacterName()
{
	if (!pLocalPlayer)
		return {};
	return pLocalPlayer->DisplayedName ? std::string(pLocalPlayer->DisplayedName) : std::string{};
}

bool SameZoneAsLocal(const CharinfoPeer& peer)
{
	const std::string local = LocalZoneShortName();
	if (local.empty() || peer.zone.short_name.empty())
		return false;
	return mq::ci_equals(peer.zone.short_name, local);
}

// NetBots-compatible state masks (Charinfo.cpp StateBits::DEAD / HOVER).
constexpr uint32_t kStateDead  = 0x00000001;
constexpr uint32_t kStateHover = 0x00100000;

bool IsDeadOrHovering(const CharinfoPeer& peer)
{
	return (peer.state_bits & (kStateDead | kStateHover)) != 0;
}

bool IsSelfName(const std::string& name)
{
	const std::string self = LocalCharacterName();
	if (self.empty() || name.empty())
		return false;
	return mq::ci_equals(name, self);
}

struct MatchSets {
	// name (lowercase) -> spawn id currently matching this watcher
	std::unordered_map<std::string, int32_t> byName;
};

struct HealWatcher {
	HealWatcherParams params;
	MatchSets matches;
};

struct BuffWatcher {
	BuffWatcherParams params;
	MatchSets matches;
};

struct CureWatcher {
	CureWatcherParams params;
	MatchSets matches;
};

std::vector<HealWatcher> s_heal;
std::vector<BuffWatcher> s_buff;
std::vector<CureWatcher> s_cure;

std::unordered_set<std::string> s_groupMembersLower; // lowercase display names, excludes self
std::unordered_set<std::string> s_interestLower;     // peers that may match any watcher

bool ClassAllowed(const std::vector<std::string>& classes, const std::string& shortName)
{
	if (classes.empty())
		return true;
	const std::string up = ToUpper(shortName);
	return std::binary_search(classes.begin(), classes.end(), up);
}

bool NameInList(const std::vector<std::string>& names, const std::string& name)
{
	const std::string lower = ToLower(name);
	for (const auto& n : names) {
		if (ToLower(n) == lower)
			return true;
	}
	return false;
}

bool InScope(WatcherScope scope, const std::string& peerName, const std::vector<std::string>& listNames)
{
	switch (scope) {
	case WatcherScope::List:
		return NameInList(listNames, peerName);
	case WatcherScope::InGroup:
	case WatcherScope::GrpAgg:
		return s_groupMembersLower.find(ToLower(peerName)) != s_groupMembersLower.end();
	case WatcherScope::All:
	case WatcherScope::Pet:
		return true;
	}
	return false;
}

bool SpellIsHot(int32_t spellId)
{
	if (spellId <= 0)
		return false;
	EQ_Spell* spell = GetSpellByID(spellId);
	return spell && IsSPAEffect(spell, SPA_HEALDOT);
}

bool HealMatches(const HealWatcherParams& p, const CharinfoPeer& peer)
{
	if (!InScope(p.scope, peer.name, p.names))
		return false;
	if (!ClassAllowed(p.classes, peer.class_info.short_name))
		return false;
	if (p.scope == WatcherScope::Pet) {
		if (peer.pet_id <= 0)
			return false;
		if (p.isHot && HasPetBuffForPeer(peer, p.spellId))
			return false;
		return peer.pet_hp >= p.minHp && peer.pet_hp <= p.maxHp;
	}
	if (p.isHot && HasBuffForPeer(peer, p.spellId))
		return false;
	return peer.pct_hps >= p.minHp && peer.pct_hps <= p.maxHp;
}

bool BuffNeedsAndStacks(const BuffWatcherParams& p, const CharinfoPeer& peer)
{
	std::unordered_set<int32_t> checkIds;
	checkIds.insert(p.spellId);
	for (int32_t id : p.equivIds)
		checkIds.insert(id);

	bool anyPresent = false;
	bool needsRefresh = false;
	bool missingAll = true;
	for (int32_t id : checkIds) {
		auto dur = GetBuffDurationForPeer(peer, id);
		if (!dur.has_value())
			continue;
		missingAll = false;
		anyPresent = true;
		if (*dur < kBuffRefreshMs)
			needsRefresh = true;
	}

	const bool needsBuff = missingAll || needsRefresh;
	if (!needsBuff)
		return false;

	if (needsRefresh && anyPresent) {
		// Refresh path: ignore self/equiv IDs for stack conflicts.
		return StacksForPeerIgnoring(peer, p.spellId, checkIds);
	}
	return StacksForPeer(peer, std::to_string(p.spellId).c_str());
}

bool BuffPetNeedsAndStacks(const BuffWatcherParams& p, const CharinfoPeer& peer)
{
	std::unordered_set<int32_t> checkIds;
	checkIds.insert(p.spellId);
	for (int32_t id : p.equivIds)
		checkIds.insert(id);

	bool anyPresent = false;
	bool needsRefresh = false;
	bool missingAll = true;
	for (int32_t id : checkIds) {
		auto dur = GetPetBuffDurationForPeer(peer, id);
		if (!dur.has_value())
			continue;
		missingAll = false;
		anyPresent = true;
		if (*dur < kBuffRefreshMs)
			needsRefresh = true;
	}

	const bool needsBuff = missingAll || needsRefresh;
	if (!needsBuff)
		return false;

	if (needsRefresh && anyPresent)
		return StacksPetForPeerIgnoring(peer, p.spellId, checkIds);
	return StacksPetForPeer(peer, std::to_string(p.spellId).c_str());
}

bool BuffMatches(const BuffWatcherParams& p, const CharinfoPeer& peer)
{
	if (!InScope(p.scope, peer.name, p.names))
		return false;
	if (!ClassAllowed(p.classes, peer.class_info.short_name))
		return false;
	if (p.scope == WatcherScope::Pet) {
		if (peer.pet_id <= 0)
			return false;
		return BuffPetNeedsAndStacks(p, peer);
	}
	if (p.height > 0.f && !(peer.height > p.height))
		return false;
	if (peer.free_buff_slots <= 0)
		return false;
	return BuffNeedsAndStacks(p, peer);
}

int32_t CureCounter(const CharinfoPeer& peer, CureType t)
{
	switch (t) {
	case CureType::Poison: return peer.count_poison;
	case CureType::Disease: return peer.count_disease;
	case CureType::Curse: return peer.count_curse;
	case CureType::Corruption: return peer.count_corruption;
	}
	return 0;
}

bool CureMatches(const CureWatcherParams& p, const CharinfoPeer& peer)
{
	if (!InScope(p.scope, peer.name, p.names))
		return false;
	if (!ClassAllowed(p.classes, peer.class_info.short_name))
		return false;
	return CureCounter(peer, p.cureType) > 0;
}

template <typename WatcherT, typename MatchFn>
void SetMatch(WatcherT& w, const std::string& nameLower, const CharinfoPeer& peer, MatchFn matchFn)
{
	const bool match = matchFn(w.params, peer);
	const int32_t spawnId = (w.params.scope == WatcherScope::Pet) ? peer.pet_id : peer.id;
	if (match && spawnId > 0)
		w.matches.byName[nameLower] = spawnId;
	else
		w.matches.byName.erase(nameLower);
}

void RemoveNameFromAll(const std::string& nameLower)
{
	for (auto& w : s_heal)
		w.matches.byName.erase(nameLower);
	for (auto& w : s_buff)
		w.matches.byName.erase(nameLower);
	for (auto& w : s_cure)
		w.matches.byName.erase(nameLower);
}

bool HealParamsEqual(const HealWatcherParams& a, const HealWatcherParams& b)
{
	return a.spellId == b.spellId
		&& a.scope == b.scope
		&& a.minHp == b.minHp
		&& a.maxHp == b.maxHp
		&& a.classes == b.classes
		&& a.names == b.names;
	// isHot is derived from spellId; omit from equality
}

bool BuffParamsEqual(const BuffWatcherParams& a, const BuffWatcherParams& b)
{
	return a.spellId == b.spellId
		&& a.scope == b.scope
		&& a.classes == b.classes
		&& a.names == b.names
		&& a.equivIds == b.equivIds
		&& a.height == b.height;
}

bool CureParamsEqual(const CureWatcherParams& a, const CureWatcherParams& b)
{
	return a.spellId == b.spellId
		&& a.cureType == b.cureType
		&& a.scope == b.scope
		&& a.classes == b.classes
		&& a.names == b.names;
}

void RebuildInterestSet()
{
	s_interestLower.clear();

	bool anyInGroup = false;
	bool anyAll = false;
	bool allClassesOpen = false;
	std::unordered_set<std::string> allClasses;

	auto noteClasses = [&](const std::vector<std::string>& classes) {
		if (classes.empty()) {
			allClassesOpen = true;
			return;
		}
		for (const auto& c : classes)
			allClasses.insert(c);
	};

	for (const auto& w : s_heal) {
		if (w.params.scope == WatcherScope::List) {
			for (const auto& n : w.params.names)
				s_interestLower.insert(ToLower(n));
		} else if (w.params.scope == WatcherScope::InGroup || w.params.scope == WatcherScope::GrpAgg) {
			anyInGroup = true;
			noteClasses(w.params.classes);
		} else if (w.params.scope == WatcherScope::All || w.params.scope == WatcherScope::Pet) {
			anyAll = true;
			noteClasses(w.params.classes);
		}
	}
	for (const auto& w : s_buff) {
		if (w.params.scope == WatcherScope::List) {
			for (const auto& n : w.params.names)
				s_interestLower.insert(ToLower(n));
		} else if (w.params.scope == WatcherScope::InGroup || w.params.scope == WatcherScope::GrpAgg) {
			anyInGroup = true;
			noteClasses(w.params.classes);
		} else if (w.params.scope == WatcherScope::All || w.params.scope == WatcherScope::Pet) {
			anyAll = true;
			noteClasses(w.params.classes);
		}
	}
	for (const auto& w : s_cure) {
		if (w.params.scope == WatcherScope::List) {
			for (const auto& n : w.params.names)
				s_interestLower.insert(ToLower(n));
		} else if (w.params.scope == WatcherScope::InGroup || w.params.scope == WatcherScope::GrpAgg) {
			anyInGroup = true;
			noteClasses(w.params.classes);
		} else if (w.params.scope == WatcherScope::All) {
			anyAll = true;
			noteClasses(w.params.classes);
		}
	}

	if (anyInGroup) {
		for (const auto& n : s_groupMembersLower)
			s_interestLower.insert(n);
	}

	if (anyAll) {
		for (const auto& kv : GetPeers()) {
			const auto& peer = *kv.second;
			if (IsSelfName(peer.name))
				continue;
			if (allClassesOpen) {
				s_interestLower.insert(ToLower(peer.name));
				continue;
			}
			const std::string up = ToUpper(peer.class_info.short_name);
			if (allClasses.find(up) != allClasses.end())
				s_interestLower.insert(ToLower(peer.name));
		}
	}
}

bool HasAllWatcher()
{
	for (const auto& w : s_heal)
		if (w.params.scope == WatcherScope::All || w.params.scope == WatcherScope::Pet) return true;
	for (const auto& w : s_buff)
		if (w.params.scope == WatcherScope::All || w.params.scope == WatcherScope::Pet) return true;
	for (const auto& w : s_cure)
		if (w.params.scope == WatcherScope::All) return true;
	return false;
}

bool PeerInterestingForAll(const CharinfoPeer& peer)
{
	bool open = false;
	std::unordered_set<std::string> classes;
	auto note = [&](WatcherScope scope, const std::vector<std::string>& c) {
		if (scope != WatcherScope::All && scope != WatcherScope::Pet) return;
		if (c.empty()) { open = true; return; }
		for (const auto& x : c) classes.insert(x);
	};
	for (const auto& w : s_heal) note(w.params.scope, w.params.classes);
	for (const auto& w : s_buff) note(w.params.scope, w.params.classes);
	for (const auto& w : s_cure) note(w.params.scope, w.params.classes);
	if (open) return true;
	return classes.find(ToUpper(peer.class_info.short_name)) != classes.end();
}

void ResyncAllPeers()
{
	for (const auto& kv : GetPeers()) {
		if (kv.second)
			SyncWatchersForPeer(kv.first, *kv.second);
	}
}

std::unordered_set<std::string> ReadGroupRosterLower()
{
	std::unordered_set<std::string> out;
	if (!pLocalPC || !pLocalPC->Group)
		return out;
	const std::string selfLower = ToLower(LocalCharacterName());
	for (int i = 0; i < MAX_GROUP_SIZE; ++i) {
		CGroupMember* member = pLocalPC->Group->GetGroupMember(i);
		if (!member)
			continue;
		const char* name = member->GetName();
		if (!name || !name[0])
			continue;
		std::string lower = ToLower(name);
		if (!selfLower.empty() && lower == selfLower)
			continue;
		out.insert(std::move(lower));
	}
	return out;
}

template <typename WatcherVec>
std::vector<int32_t> UnionSpawnIds(const WatcherVec& watchers, WatcherScope scope, int32_t spellId)
{
	std::unordered_set<int32_t> ids;
	for (const auto& w : watchers) {
		if (w.params.scope != scope || w.params.spellId != spellId)
			continue;
		for (const auto& kv : w.matches.byName) {
			if (kv.second > 0)
				ids.insert(kv.second);
		}
	}
	std::vector<int32_t> out(ids.begin(), ids.end());
	std::sort(out.begin(), out.end());
	return out;
}

} // namespace

bool ParseWatcherKind(const std::string& s, WatcherKind* out)
{
	if (!out) return false;
	const std::string u = ToUpper(s);
	if (u == "HEAL") { *out = WatcherKind::Heal; return true; }
	if (u == "BUFF") { *out = WatcherKind::Buff; return true; }
	if (u == "CURE") { *out = WatcherKind::Cure; return true; }
	return false;
}

bool ParseWatcherScope(const std::string& s, WatcherScope* out)
{
	if (!out) return false;
	const std::string u = ToUpper(s);
	if (u == "LIST") { *out = WatcherScope::List; return true; }
	if (u == "INGROUP") { *out = WatcherScope::InGroup; return true; }
	if (u == "GRPAGG") { *out = WatcherScope::GrpAgg; return true; }
	if (u == "ALL") { *out = WatcherScope::All; return true; }
	if (u == "PET") { *out = WatcherScope::Pet; return true; }
	return false;
}

bool ParseCureType(const std::string& s, CureType* out)
{
	if (!out) return false;
	const std::string u = ToUpper(s);
	if (u == "POISON") { *out = CureType::Poison; return true; }
	if (u == "DISEASE") { *out = CureType::Disease; return true; }
	if (u == "CURSE") { *out = CureType::Curse; return true; }
	if (u == "CORRUPTION") { *out = CureType::Corruption; return true; }
	return false;
}

const char* WatcherKindToString(WatcherKind k)
{
	switch (k) {
	case WatcherKind::Heal: return "HEAL";
	case WatcherKind::Buff: return "BUFF";
	case WatcherKind::Cure: return "CURE";
	}
	return "";
}

const char* WatcherScopeToString(WatcherScope s)
{
	switch (s) {
	case WatcherScope::List: return "LIST";
	case WatcherScope::InGroup: return "INGROUP";
	case WatcherScope::GrpAgg: return "GRPAGG";
	case WatcherScope::All: return "ALL";
	case WatcherScope::Pet: return "PET";
	}
	return "";
}

const char* CureTypeToString(CureType t)
{
	switch (t) {
	case CureType::Poison: return "POISON";
	case CureType::Disease: return "DISEASE";
	case CureType::Curse: return "CURSE";
	case CureType::Corruption: return "CORRUPTION";
	}
	return "";
}

bool RegisterHealWatcher(const HealWatcherParams& params)
{
	HealWatcherParams p = params;
	if (p.spellId <= 0)
		return false;
	NormalizeClassList(p.classes);
	NormalizeNameList(p.names);
	if (p.scope == WatcherScope::List && p.names.empty())
		return false;
	p.isHot = SpellIsHot(p.spellId);

	for (auto& w : s_heal) {
		if (HealParamsEqual(w.params, p))
			return true; // idempotent
	}
	HealWatcher w;
	w.params = std::move(p);
	s_heal.push_back(std::move(w));
	RebuildInterestSet();
	ResyncAllPeers();
	return true;
}

bool DeregisterHealWatcher(const HealWatcherParams& params)
{
	HealWatcherParams p = params;
	NormalizeClassList(p.classes);
	NormalizeNameList(p.names);
	auto it = std::remove_if(s_heal.begin(), s_heal.end(), [&](const HealWatcher& w) {
		return HealParamsEqual(w.params, p);
	});
	if (it == s_heal.end())
		return false;
	s_heal.erase(it, s_heal.end());
	RebuildInterestSet();
	return true;
}

bool RegisterBuffWatcher(const BuffWatcherParams& params)
{
	BuffWatcherParams p = params;
	if (p.spellId <= 0)
		return false;
	NormalizeClassList(p.classes);
	NormalizeNameList(p.names);
	NormalizeEquivIds(p.equivIds);
	if (p.scope == WatcherScope::List && p.names.empty())
		return false;

	for (auto& w : s_buff) {
		if (BuffParamsEqual(w.params, p))
			return true;
	}
	BuffWatcher w;
	w.params = std::move(p);
	s_buff.push_back(std::move(w));
	RebuildInterestSet();
	ResyncAllPeers();
	return true;
}

bool DeregisterBuffWatcher(const BuffWatcherParams& params)
{
	BuffWatcherParams p = params;
	NormalizeClassList(p.classes);
	NormalizeNameList(p.names);
	NormalizeEquivIds(p.equivIds);
	auto it = std::remove_if(s_buff.begin(), s_buff.end(), [&](const BuffWatcher& w) {
		return BuffParamsEqual(w.params, p);
	});
	if (it == s_buff.end())
		return false;
	s_buff.erase(it, s_buff.end());
	RebuildInterestSet();
	return true;
}

bool RegisterCureWatcher(const CureWatcherParams& params)
{
	CureWatcherParams p = params;
	if (p.spellId <= 0)
		return false;
	if (p.scope == WatcherScope::Pet)
		return false; // PET scope is HEAL/BUFF only
	NormalizeClassList(p.classes);
	NormalizeNameList(p.names);
	if (p.scope == WatcherScope::List && p.names.empty())
		return false;

	for (auto& w : s_cure) {
		if (CureParamsEqual(w.params, p))
			return true;
	}
	CureWatcher w;
	w.params = std::move(p);
	s_cure.push_back(std::move(w));
	RebuildInterestSet();
	ResyncAllPeers();
	return true;
}

bool DeregisterCureWatcher(const CureWatcherParams& params)
{
	CureWatcherParams p = params;
	NormalizeClassList(p.classes);
	NormalizeNameList(p.names);
	auto it = std::remove_if(s_cure.begin(), s_cure.end(), [&](const CureWatcher& w) {
		return CureParamsEqual(w.params, p);
	});
	if (it == s_cure.end())
		return false;
	s_cure.erase(it, s_cure.end());
	RebuildInterestSet();
	return true;
}

void ClearWatchers()
{
	s_heal.clear();
	s_buff.clear();
	s_cure.clear();
	s_interestLower.clear();
}

void ClearWatchers(WatcherKind kind)
{
	switch (kind) {
	case WatcherKind::Heal: s_heal.clear(); break;
	case WatcherKind::Buff: s_buff.clear(); break;
	case WatcherKind::Cure: s_cure.clear(); break;
	}
	RebuildInterestSet();
}

std::vector<int32_t> GetWatchList(WatcherKind kind, WatcherScope scope, int32_t spellId)
{
	switch (kind) {
	case WatcherKind::Heal: return UnionSpawnIds(s_heal, scope, spellId);
	case WatcherKind::Buff: return UnionSpawnIds(s_buff, scope, spellId);
	case WatcherKind::Cure: return UnionSpawnIds(s_cure, scope, spellId);
	}
	return {};
}

int GetWatchCount(WatcherKind kind, WatcherScope scope, int32_t spellId)
{
	return static_cast<int>(GetWatchList(kind, scope, spellId).size());
}

namespace {

template <typename WatcherT>
std::vector<WatchMatchPeer> MatchesFromWatcher(const WatcherT& w)
{
	std::vector<WatchMatchPeer> out;
	out.reserve(w.matches.byName.size());
	for (const auto& kv : w.matches.byName) {
		WatchMatchPeer m;
		m.spawnId = kv.second;
		m.name = kv.first;
		for (const auto& peerKv : GetPeers()) {
			if (ToLower(peerKv.first) == kv.first) {
				m.name = peerKv.first;
				break;
			}
		}
		out.push_back(std::move(m));
	}
	std::sort(out.begin(), out.end(), [](const WatchMatchPeer& a, const WatchMatchPeer& b) {
		return ToLower(a.name) < ToLower(b.name);
	});
	return out;
}

} // namespace

std::vector<HealWatcherInfo> ListHealWatchers()
{
	std::vector<HealWatcherInfo> out;
	out.reserve(s_heal.size());
	for (const auto& w : s_heal) {
		HealWatcherInfo info;
		info.params = w.params;
		info.matches = MatchesFromWatcher(w);
		out.push_back(std::move(info));
	}
	return out;
}

std::vector<BuffWatcherInfo> ListBuffWatchers()
{
	std::vector<BuffWatcherInfo> out;
	out.reserve(s_buff.size());
	for (const auto& w : s_buff) {
		BuffWatcherInfo info;
		info.params = w.params;
		info.matches = MatchesFromWatcher(w);
		out.push_back(std::move(info));
	}
	return out;
}

std::vector<CureWatcherInfo> ListCureWatchers()
{
	std::vector<CureWatcherInfo> out;
	out.reserve(s_cure.size());
	for (const auto& w : s_cure) {
		CureWatcherInfo info;
		info.params = w.params;
		info.matches = MatchesFromWatcher(w);
		out.push_back(std::move(info));
	}
	return out;
}

void SyncWatchersForPeer(const std::string& name, const CharinfoPeer& peer)
{
	if (name.empty() || IsSelfName(name))
		return;

	const std::string nameLower = ToLower(name);
	bool interested = s_interestLower.find(nameLower) != s_interestLower.end();
	if (!interested && HasAllWatcher() && PeerInterestingForAll(peer)) {
		s_interestLower.insert(nameLower);
		interested = true;
	}
	if (!interested) {
		RemoveNameFromAll(nameLower);
		return;
	}
	if (!SameZoneAsLocal(peer)) {
		RemoveNameFromAll(nameLower);
		return;
	}
	if (IsDeadOrHovering(peer)) {
		RemoveNameFromAll(nameLower);
		return;
	}

	for (auto& w : s_heal)
		SetMatch(w, nameLower, peer, HealMatches);
	for (auto& w : s_buff)
		SetMatch(w, nameLower, peer, BuffMatches);
	for (auto& w : s_cure)
		SetMatch(w, nameLower, peer, CureMatches);
}

void RemoveWatchersForPeer(const std::string& name)
{
	if (name.empty())
		return;
	RemoveNameFromAll(ToLower(name));
}

void RefreshGroupRosterAndWatchers()
{
	auto next = ReadGroupRosterLower();
	if (next == s_groupMembersLower)
		return;
	s_groupMembersLower = std::move(next);
	RebuildInterestSet();
	ResyncAllPeers();
}

void ResyncAllWatchers()
{
	s_groupMembersLower = ReadGroupRosterLower();
	RebuildInterestSet();
	ResyncAllPeers();
}

} // namespace charinfo
