# Abilities (the Э menu), locked abilities

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

- Abilities (release, live 2026-11-29): GameObjectTypeClass +0x1AB0 vector<SpecialAbilityDataClass*>
  (Unit_Abilities_Data): +0x18 UnitAbilityType number, +0x20 Effective_Radius, +0x24
  Recharge_Seconds, +0x68 GUI_Activated_Ability_Name. +0x1A98 vector<SpecialAbilityClass*> (the
  Abilities list): +0x18 XMLName, +0x60 TypeCategories mask (Applicable_Unit_Categories). Type
  CategoryMask +0x1648 (Infantry 0x80, Vehicle 0x100, Structure 0x400, LandHero 0x400000).
  Number -> name table researchbility_types.tsv (release registration +5DEA20, debug checked).
  Names: TEXT_TOOLTIP_ABILITY_<NAME>_NAME. Lua Activate_Ability(name, bool|object|position) sends
  the game's TacticalSpecialAbilityEvent / SetUnitAbilityModeEvent (debug
  GameObjectWrapper::Activate_Ability_Internal); a target outside the ability's categories is
  silently ignored (Force Crush is Vehicle only; on infantry it did nothing). Many hero abilities
  autofire for the player's units too.
- Locked abilities (Ghidra + live 2026-11-29, Nal Hutta): GameObjectClass keeps one ability
  object per kind at obj + (kind + 0x3D) * 16; has = +3986B0(obj, kind); usable = +39BBD0(obj,
  kind): false when that object's +0x220 flag is set and the player lacks the black market item
  (id +0x88 -> +48F4D0(&+A2AA78, id) = BlackMarketItemClass: +0x08 name, +0xC0 text key
  TEXT_BM_WEAPON_SYNC, +0xE0 tooltip). Interceptor IV Full Salvo = kind 62, needs "Full Salvo
  Synchronization". That is why Lua Is_Ability_Ready stayed false and Activate_Ability did
  nothing; the Э menu now says "не куплено, нужно: Full Salvo Synchronization" and on Enter
  "сначала купите ... на чёрном рынке". dev gcall parses numbers as hex (62 = 0x3E).
