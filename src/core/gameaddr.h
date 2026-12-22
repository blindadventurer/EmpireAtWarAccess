#pragma once
// The game addresses the core uses, one table per game build (the shared core: Forces of
// Corruption and the original Empire at War run the same Alamo engine from two different
// StarWarsG.exe files). The table is picked by the exe's PE TimeDateStamp and SizeOfImage, the
// same identity the loader checks (src\loader\loader.cpp kBuilds). An unknown exe gets no table:
// GameAddrsSelect() returns false and the core stays silent instead of calling wrong addresses.
// Values are RVAs (offsets from the exe base). 0 = not known for that build (the feature is off).
#include <cstdint>

struct GameAddrs {
    const wchar_t* name;
    uint32_t timeStamp, sizeOfImage;
    bool foc;  // Forces of Corruption features: corruption, black market, planet abilities

    // globals (data)
    uintptr_t gameModeManager, activeMode, playerList, gamePlayUI, commandBar, cinematics,
        outgoingQueue, binkMovie, typeManager, tutorial, blackMarketTable, gameText, dialogManager,
        landModeVtable, spaceModeVtable;
    uintptr_t dataStart, dataSize, textEnd;  // .data section and the end of .text

    // functions
    uintptr_t gameNew, localPlayer, localPlayerId, playerById, objectType, screenRay, terrainPoint,
        leaveMovieCamera, popCountA, popCountB, popCap, countEverBuilt, countExisting,
        countInProduction, gmmObjectById, gmmPersistence, isPausedForBattle, isMultiplayerTactical,
        clickTacticalBattle, clickAutoresolve, outgoingQueueAdd, moveEventCtor, moveEventInit,
        moveObjEventCtor, moveObjEventInit, reinforceEventCtor, reinforceEventInit, landSlotFn,
        spaceSlotFn, spaceCanReinforce, requestBuild, canQueue, selectPlanet, buildItem,
        buildTactical, canProduce, positionCamera, selectObject, luaTouserdata, retreatRequest,
        comboSelectEntry, listboxRefresh, listboxScrollbar;

    // Forces of Corruption only
    uintptr_t storyDropVeto, canUsePlanetAbility, hasAbility, abilityUsable, blackMarketItem,
        specialAbilityEventCtor, specialAbilityEventInit, selectCorruption, closeCorruption,
        buyBlackMarket, closeBlackMarket, choiceCredits, choiceMissions, choicePlanet, choiceUnits;
};

extern const GameAddrs* G;  // the running game's table, null before GameAddrsSelect()

// Picks the table for the exe at gameBase; false for an unknown build. Call once at start.
bool GameAddrsSelect(uintptr_t gameBase);
