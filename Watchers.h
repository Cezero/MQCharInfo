#pragma once

#include "CharinfoPeer.h"
#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace charinfo {

enum class WatcherKind {
	Heal,
	Buff,
	Cure,
};

enum class WatcherScope {
	List,
	InGroup,
	GrpAgg,
	All,
	Pet,
};

enum class CureType {
	Poison,
	Disease,
	Curse,
	Corruption,
};

bool ParseWatcherKind(const std::string& s, WatcherKind* out);
bool ParseWatcherScope(const std::string& s, WatcherScope* out);
bool ParseCureType(const std::string& s, CureType* out);
const char* WatcherKindToString(WatcherKind k);
const char* WatcherScopeToString(WatcherScope s);
const char* CureTypeToString(CureType t);

struct HealWatcherParams {
	int32_t spellId = 0;
	WatcherScope scope = WatcherScope::All;
	int32_t minHp = 0;
	int32_t maxHp = 100;
	std::vector<std::string> classes;
	std::vector<std::string> names;
	// Set at RegisterHealWatcher from SPA_HEALDOT (100); not part of Lua signature input.
	bool isHot = false;
};

struct BuffWatcherParams {
	int32_t spellId = 0;
	WatcherScope scope = WatcherScope::All;
	std::vector<std::string> classes;
	std::vector<std::string> names;
	std::vector<int32_t> equivIds;
	float height = 0.f; // 0 = unset; match when peer.height > height
};

struct CureWatcherParams {
	int32_t spellId = 0;
	CureType cureType = CureType::Poison;
	WatcherScope scope = WatcherScope::All;
	std::vector<std::string> classes;
	std::vector<std::string> names;
};

bool RegisterHealWatcher(const HealWatcherParams& params);
bool DeregisterHealWatcher(const HealWatcherParams& params);
bool RegisterBuffWatcher(const BuffWatcherParams& params);
bool DeregisterBuffWatcher(const BuffWatcherParams& params);
bool RegisterCureWatcher(const CureWatcherParams& params);
bool DeregisterCureWatcher(const CureWatcherParams& params);

void ClearWatchers();
void ClearWatchers(WatcherKind kind);

std::vector<int32_t> GetWatchList(WatcherKind kind, WatcherScope scope, int32_t spellId);
int GetWatchCount(WatcherKind kind, WatcherScope scope, int32_t spellId);

// Introspection for settings UI: registered watchers + current matching peers (name, spawnId).
struct WatchMatchPeer {
	std::string name;
	int32_t spawnId = 0;
};

struct HealWatcherInfo {
	HealWatcherParams params;
	std::vector<WatchMatchPeer> matches;
};

struct BuffWatcherInfo {
	BuffWatcherParams params;
	std::vector<WatchMatchPeer> matches;
};

struct CureWatcherInfo {
	CureWatcherParams params;
	std::vector<WatchMatchPeer> matches;
};

std::vector<HealWatcherInfo> ListHealWatchers();
std::vector<BuffWatcherInfo> ListBuffWatchers();
std::vector<CureWatcherInfo> ListCureWatchers();

// Sync watch membership for a peer after Publish/Update. No-op for self / out of interest / wrong zone.
void SyncWatchersForPeer(const std::string& name, const CharinfoPeer& peer);
void RemoveWatchersForPeer(const std::string& name);

// Refresh local group roster from pLocalPC->Group; re-sync INGROUP/GRPAGG when membership changes.
void RefreshGroupRosterAndWatchers();

// Re-evaluate all peers against watchers (e.g. after zoning).
void ResyncAllWatchers();

} // namespace charinfo
