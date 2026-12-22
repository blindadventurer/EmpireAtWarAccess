# Shared core for Empire at War + Forces of Corruption (address tables, EaW port)

Moved word for word from NOTEBOOK.md on 2026-12-16; the dates in the lines are when each was written. The summary and the index of notes are in NOTEBOOK.md.

  - Done: every game RVA of the core is a named field of src\core\gameaddr.h (table per exe,
    picked by PE TimeDateStamp + SizeOfImage; unknown exe -> core says so and stays off). FoC
    table proven unchanged in the running game (core generation 56, 15:06). Backup of the code
    before the change: src_backup_before_sharedcore\ (delete when the shared core is proven).
  - Done: EaW function/global RVAs ported by tools\port_rvas.py (research\port_eaw.txt); EaW
    rows in gameaddr.cpp (kEaW, NOT registered) and in the loader (kBuilds, built, not deployed:
    the loader changes only with the game closed). Missing in EaW: popCountA (+2ABA70),
    countExisting (+281DF0), canQueue (+497140), spaceCanReinforce (EaW SpaceModeClass slot
    +0x268 = +45E260, other length: HYPOTHESIS), abilityUsable; the FoC-only features stay 0.
  - Next: field offsets. The EaW classes are smaller (debug PDBs: CommandBarClass 0x22D0 vs
    0x2B80, GameObjectTypeClass 0x2258 vs 0x2990, GameModeClass 0x2B0 vs 0x320, PlayerClass 0x3E0
    vs 0x4D0, GameObjectClass 0x678 vs 0x8E0), so every offset the core reads must get a named
    table entry: EaW release = FoC release + (EaW debug - FoC debug) of the same field
    (tools\pdbtypes\pdbtypes.exe <pdb> class <name>), checked live. Then install the loader in
    GameData (ask the player first), first EaW launch, menus, battle, campaign.
