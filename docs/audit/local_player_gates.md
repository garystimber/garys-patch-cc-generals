# Local-player gates inside GameLogic (script-extracted)

On the dedicated server there is no meaningful local player. Each site must become an event with an explicit audience (owner player / allies / everyone who can see the position) or be ignored when it is pure presentation.

| File:line | Code |
|---|---|
| Object/Behavior/OverchargeBehavior.cpp:129 | `if( us->isLocallyControlled() )` |
| Object/Collide/CrateCollide/ConvertToHijackedVehicleCrateCollide.cpp:158 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageCommandCenterCrateCollide.cpp:139 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageFakeBuilding.cpp:134 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageInternetCenterCrateCollide.cpp:169 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageMilitaryFactoryCrateCollide.cpp:142 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotagePowerPlantCrateCollide.cpp:134 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageSuperweaponCrateCollide.cpp:139 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageSupplyCenterCrateCollide.cpp:155 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageSupplyCenterCrateCollide.cpp:176 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageSupplyDropzoneCrateCollide.cpp:165 | `if( other->isLocallyViewed() )` |
| Object/Collide/CrateCollide/SabotageSupplyDropzoneCrateCollide.cpp:186 | `if( other->isLocallyViewed() )` |
| Object/Contain/CaveContain.cpp:323 | `const Player* controller = getApparentControllingPlayer(ThePlayerList->getLocalPlayer());` |
| Object/Contain/GarrisonContain.cpp:1258 | `if( detected // (getApparentControllingPlayer(ThePlayerList->getLocalPlayer()) == getObject()->getControllingPlayer()) )` |
| Object/Contain/GarrisonContain.cpp:1273 | `const Player* controller = getApparentControllingPlayer(ThePlayerList->getLocalPlayer());` |
| Object/Contain/RiderChangeContain.cpp:327 | `if( bike->isLocallyControlled() && containDraw->isSelected() )` |
| Object/Object.cpp:1777 | `// Object::isLocallyControlled` |
| Object/Object.cpp:1779 | `Bool Object::isLocallyControlled() const` |
| Object/Object.cpp:1781 | `return getControllingPlayer() == ThePlayerList->getLocalPlayer();` |
| Object/Object.cpp:1785 | `// Object::isLocallyViewed` |
| Object/Object.cpp:1787 | `Bool Object::isLocallyViewed() const` |
| Object/Object.cpp:1793 | `// Object::isLocallyControlled` |
| Object/Object.cpp:1972 | `isLocallyControlled() &&` |
| Object/Object.cpp:4793 | `if (isLocallyViewed() && !selfInflicted) // wasLocallyViewed? :-)` |
| Object/Update/AIUpdate/DozerAIUpdate.cpp:614 | `if( dozer->isLocallyViewed() )` |
| Object/Update/ProductionUpdate.cpp:868 | `if( us->isLocallyViewed() && !upgrade->getDisplayNameLabel().isEmpty() )` |
| Object/Update/SpecialAbilityUpdate.cpp:1035 | `if( target && target->isLocallyViewed() )` |
| Object/Update/SpecialAbilityUpdate.cpp:1070 | `if( spTemplate->getSpecialPowerType() == SPECIAL_BLACKLOTUS_CAPTURE_BUILDING && target && target->isLocallyViewed() )` |
| Object/Update/SpecialAbilityUpdate.cpp:1465 | `if( target && target->isLocallyViewed() )` |
| Object/Update/SpecialAbilityUpdate.cpp:1515 | `if( target && target->isLocallyViewed() )` |
| Object/Update/SpectreGunshipDeploymentUpdate.cpp:239 | `TheGameLogic->selectObject( newGunship, TRUE, getObject()->getControllingPlayer()->getPlayerMask(), newGunship->isLocallyControlled() );` |
| Object/Update/StealthUpdate.cpp:798 | `if( self->isLocallyControlled() )` |
| Object/Update/StealthUpdate.cpp:1014 | `Player *clientPlayer = ThePlayerList->getLocalPlayer();` |
| Object/Upgrade/ReplaceObjectUpgrade.cpp:133 | `if (replacementObject->isLocallyControlled())` |
| ScriptEngine/ScriptActions.cpp:215 | `const Player *localPlayer = ThePlayerList->getLocalPlayer();` |
| ScriptEngine/ScriptActions.cpp:239 | `const Player *localPlayer = ThePlayerList->getLocalPlayer();` |
| ScriptEngine/ScriptActions.cpp:350 | `audioEvent.setPlayerIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());` |
| ScriptEngine/ScriptActions.cpp:367 | `audioEvent.setPlayerIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());` |
| ScriptEngine/ScriptActions.cpp:2818 | `speech.setPlayerIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());` |
| ScriptEngine/ScriptActions.cpp:2963 | `TheRadar->hide(ThePlayerList->getLocalPlayer()->getPlayerIndex(), true);` |
| ScriptEngine/ScriptActions.cpp:2971 | `TheRadar->hide(ThePlayerList->getLocalPlayer()->getPlayerIndex(), false);` |
| ScriptEngine/ScriptActions.cpp:3369 | `event.setPlayerIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());` |
| ScriptEngine/ScriptActions.cpp:5079 | `audioEvent.setPlayerIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());` |
| ScriptEngine/ScriptActions.cpp:5120 | `TheRadar->forceOn(ThePlayerList->getLocalPlayer()->getPlayerIndex(), true);` |
| ScriptEngine/ScriptActions.cpp:5128 | `TheRadar->forceOn(ThePlayerList->getLocalPlayer()->getPlayerIndex(), false);` |
| ScriptEngine/ScriptEngine.cpp:5835 | `return ThePlayerList->getLocalPlayer();` |
| ScriptEngine/ScriptEngine.cpp:5960 | `return ThePlayerList->getLocalPlayer()->getDefaultTeam();` |
| ScriptEngine/ScriptEngine.cpp:9379 | `event.setPlayerIndex(ThePlayerList->getLocalPlayer()->getPlayerIndex());` |
| System/GameLogic.cpp:1685 | `Player *localPlayer = ThePlayerList->getLocalPlayer();` |
| System/GameLogic.cpp:2443 | `TheGameLogic->selectObject(obj, TRUE, obj->getControllingPlayer()->getPlayerMask(), obj->isLocallyControlled());` |
| System/GameLogic.cpp:4138 | `if( obj->isLocallyControlled() )` |
