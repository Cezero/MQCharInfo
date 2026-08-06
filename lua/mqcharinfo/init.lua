--- Lua definition for MQCharinfo: documented façade over plugin.charinfo.
--- Copy this mqcharinfo folder to your MacroQuest install's lua/ directory
--- (e.g. MacroQuest/lua/mqcharinfo/) so require("mqcharinfo") works.
--- Runtime behavior is identical to require("plugin.charinfo"); this module
--- adds EmmyLua annotations for IDE support and a stable Lua-facing API.

---@class CharinfoPeerSpell
---@field Name string
---@field ID number
---@field Category number
---@field Level number

---@class CharinfoPeerBuffEntry
---@field Duration number
---@field Spell CharinfoPeerSpell

---@class CharinfoPeerClass
---@field Name string
---@field ShortName string
---@field ID number

---@class CharinfoPeerTarget
---@field Name string
---@field ID number

---@class CharinfoPeerZone
---@field Name string
---@field ShortName string
---@field ID number
---@field InstanceID number
---@field X number
---@field Y number
---@field Z number
---@field Heading number
---@field Distance number|nil Client-side only; nil if peer not in same zone/instance.

---@class CharinfoPeerExperience
---@field PctExp number
---@field PctAAExp number
---@field PctGroupLeaderExp number
---@field TotalAA number
---@field AASpent number
---@field AAUnused number
---@field AAAssigned number

---@class CharinfoPeerMakeCamp
---@field Status number
---@field X number
---@field Y number
---@field Radius number
---@field Distance number

---@class CharinfoPeerMacro
---@field MacroState number 0=none, 1=running, 2=paused
---@field MacroName string

---@class CharinfoPeerLuaScript
---@field PID number
---@field Name string
---@field Path string
---@field Status string
---@field Arguments string[]

---@class CharinfoPeerLua
---@field Scripts CharinfoPeerLuaScript[]

---@class CharinfoPeer
---@field Name string
---@field ID number
---@field Level number
---@field Height number
---@field PctHPs number
---@field PctMana number
---@field PctAggro number Same as Me.PctAggro (0–100).
---@field TargetHP number
---@field FreeBuffSlots number
---@field Detrimentals number
---@field CountPoison number
---@field CountDisease number
---@field CountCurse number
---@field CountCorruption number
---@field PetHP number
---@field MaxEndurance number
---@field CurrentHP number
---@field MaxHP number
---@field CurrentMana number
---@field MaxMana number
---@field CurrentEndurance number
---@field PctEndurance number
---@field PetID number
---@field PetAffinity boolean
---@field NoCure number
---@field LifeDrain number
---@field ManaDrain number
---@field EnduDrain number
---@field Version number
---@field CombatState number
---@field CastingSpellID number
---@field State string[]
---@field BuffState string[]
---@field Buff CharinfoPeerBuffEntry[]
---@field ShortBuff CharinfoPeerBuffEntry[]
---@field PetBuff CharinfoPeerBuffEntry[]
---@field Gems CharinfoPeerSpell[]
---@field FreeInventory number[]
---@field Class CharinfoPeerClass
---@field Target CharinfoPeerTarget
---@field Zone CharinfoPeerZone
---@field Experience CharinfoPeerExperience|nil
---@field MakeCamp CharinfoPeerMakeCamp|nil
---@field Macro CharinfoPeerMacro|nil
---@field Lua CharinfoPeerLua|nil
---@field Stacks fun(self: CharinfoPeer, spell: string|number): boolean
---@field StacksPet fun(self: CharinfoPeer, spell: string|number): boolean
---@field HasBuff fun(self: CharinfoPeer, spell: string|number): boolean
---@field GetBuffDuration fun(self: CharinfoPeer, spell: string|number): number|nil
---@field HasPetBuff fun(self: CharinfoPeer, spell: string|number): boolean
---@field GetPetBuffDuration fun(self: CharinfoPeer, spell: string|number): number|nil

---@class CharinfoModule
--- Module is also callable: charinfo(name) returns the same as charinfo.GetInfo(name).
---@field GetInfo fun(name: string): CharinfoPeer|nil
---@field GetPeers fun(): string[]
---@field GetPeerCnt fun(): number
---@field GetInjuredPeers fun(): string[]
---@field RegisterHealWatcher fun(params: table): boolean
---@field DeregisterHealWatcher fun(params: table): boolean
---@field RegisterBuffWatcher fun(params: table): boolean
---@field DeregisterBuffWatcher fun(params: table): boolean
---@field RegisterCureWatcher fun(params: table): boolean
---@field DeregisterCureWatcher fun(params: table): boolean
---@field GetWatchList fun(kind: string, scope: string, spellId: number): number[]
---@field GetWatchCount fun(kind: string, scope: string, spellId: number): number
---@field ClearWatchers fun(kind?: string)

local native = require("plugin.charinfo")

---@type CharinfoModule
local M = {
	GetInfo = native.GetInfo,
	GetPeers = native.GetPeers,
	GetPeerCnt = native.GetPeerCnt,
	GetInjuredPeers = native.GetInjuredPeers,
	RegisterHealWatcher = native.RegisterHealWatcher,
	DeregisterHealWatcher = native.DeregisterHealWatcher,
	RegisterBuffWatcher = native.RegisterBuffWatcher,
	DeregisterBuffWatcher = native.DeregisterBuffWatcher,
	RegisterCureWatcher = native.RegisterCureWatcher,
	DeregisterCureWatcher = native.DeregisterCureWatcher,
	GetWatchList = native.GetWatchList,
	GetWatchCount = native.GetWatchCount,
	ClearWatchers = native.ClearWatchers,
}

setmetatable(M, {
	__call = function(_, name)
		return M.GetInfo(name)
	end,
})

return M
