# Network message argument schema (script-extracted from handler bodies)

Args: index:field as read via msg->getArgument(i)->field. VARARGS = handler loops over getArgumentCount(). "inline" = handled directly in the switch.

| Message | Handler | Args read (index:field) | Case line | Handler line |
|---|---|---|---|---|
| MSG_CREATE_SELECTED_GROUP | onCreateSelectedGroup | 0:boolean, VARARGS, i:objectID | 727 | 2034 |
| MSG_CREATE_SELECTED_GROUP_NO_SOUND | onCreateSelectedGroup | 0:boolean, VARARGS, i:objectID | 726 | 2034 |
| MSG_DESTROY_SELECTED_GROUP | onDestroySelectedGroup | none | 737 | 2070 |
| MSG_REMOVE_FROM_SELECTED_GROUP | onRemoveFromSelectedGroup | VARARGS, i:objectID | 732 | 2053 |
| MSG_SELECTED_GROUP_COMMAND | inline | none | 742 | - |
| MSG_CREATE_TEAM0 | onCreateTeam | none | 771 | 2373 |
| MSG_CREATE_TEAM1 | onCreateTeam | none | 772 | 2373 |
| MSG_CREATE_TEAM2 | onCreateTeam | none | 773 | 2373 |
| MSG_CREATE_TEAM3 | onCreateTeam | none | 774 | 2373 |
| MSG_CREATE_TEAM4 | onCreateTeam | none | 775 | 2373 |
| MSG_CREATE_TEAM5 | onCreateTeam | none | 776 | 2373 |
| MSG_CREATE_TEAM6 | onCreateTeam | none | 777 | 2373 |
| MSG_CREATE_TEAM7 | onCreateTeam | none | 778 | 2373 |
| MSG_CREATE_TEAM8 | onCreateTeam | none | 779 | 2373 |
| MSG_CREATE_TEAM9 | onCreateTeam | none | 780 | 2373 |
| MSG_SELECT_TEAM0 | onSelectTeam | none | 785 | 2381 |
| MSG_SELECT_TEAM1 | onSelectTeam | none | 786 | 2381 |
| MSG_SELECT_TEAM2 | onSelectTeam | none | 787 | 2381 |
| MSG_SELECT_TEAM3 | onSelectTeam | none | 788 | 2381 |
| MSG_SELECT_TEAM4 | onSelectTeam | none | 789 | 2381 |
| MSG_SELECT_TEAM5 | onSelectTeam | none | 790 | 2381 |
| MSG_SELECT_TEAM6 | onSelectTeam | none | 791 | 2381 |
| MSG_SELECT_TEAM7 | onSelectTeam | none | 792 | 2381 |
| MSG_SELECT_TEAM8 | onSelectTeam | none | 793 | 2381 |
| MSG_SELECT_TEAM9 | onSelectTeam | none | 794 | 2381 |
| MSG_ADD_TEAM0 | onAddTeam | none | 799 | 2389 |
| MSG_ADD_TEAM1 | onAddTeam | none | 800 | 2389 |
| MSG_ADD_TEAM2 | onAddTeam | none | 801 | 2389 |
| MSG_ADD_TEAM3 | onAddTeam | none | 802 | 2389 |
| MSG_ADD_TEAM4 | onAddTeam | none | 803 | 2389 |
| MSG_ADD_TEAM5 | onAddTeam | none | 804 | 2389 |
| MSG_ADD_TEAM6 | onAddTeam | none | 805 | 2389 |
| MSG_ADD_TEAM7 | onAddTeam | none | 806 | 2389 |
| MSG_ADD_TEAM8 | onAddTeam | none | 807 | 2389 |
| MSG_ADD_TEAM9 | onAddTeam | none | 808 | 2389 |
| MSG_DO_WEAPON | onDoWeapon | 0:integer, 1:integer | 463 | 995 |
| MSG_DO_WEAPON_AT_LOCATION | onDoWeaponAtLocation | 0:integer, 1:location, 2:integer | 498 | 1127 |
| MSG_DO_WEAPON_AT_OBJECT | onDoWeaponAtObject | 0:integer, 1:objectID, 2:integer | 478 | 1054 |
| MSG_DO_SPECIAL_POWER | onDoSpecialPower | 0:integer, 1:integer, 2:objectID | 503 | 1144 |
| MSG_DO_SPECIAL_POWER_AT_LOCATION | onDoSpecialPowerAtLocation | VARARGS, argumentIndex++:integer, argumentIndex++:location, argumentIndex++:real, argumentIndex++:objectID | 508 | 1191 |
| MSG_DO_SPECIAL_POWER_AT_OBJECT | onDoSpecialPowerAtObject | 0:integer, 1:objectID, 2:integer, 3:objectID | 513 | 1251 |
| MSG_SET_RALLY_POINT | onSetRallyPoint | 0:objectID, 1:location | 458 | 969 |
| MSG_PURCHASE_SCIENCE | onPurchaseScience | 0:integer | 818 | 2443 |
| MSG_QUEUE_UPGRADE | onQueueUpgrade | 1:integer | 665 | 1784 |
| MSG_CANCEL_UPGRADE | onCancelUpgrade | 0:integer | 670 | 1796 |
| MSG_QUEUE_UNIT_CREATE | onQueueUnitCreate | 0:integer, 1:integer | 675 | 1826 |
| MSG_CANCEL_UNIT_CREATE | onCancelUnitCreate | 0:integer | 680 | 1859 |
| MSG_DOZER_CONSTRUCT | onDozerConstruct | 0:integer, 1:location, 2:real, 3:location | 685 | 1889 |
| MSG_DOZER_CONSTRUCT_LINE | onDozerConstruct | 0:integer, 1:location, 2:real, 3:location | 686 | 1889 |
| MSG_DOZER_CANCEL_CONSTRUCT | onDozerCancelConstruct | none | 691 | 1937 |
| MSG_SELL | onSell | none | 696 | 1976 |
| MSG_EXIT | onExit | 0:objectID | 600 | 1504 |
| MSG_EVACUATE | onEvacuate | VARARGS, 0:location | 605 | 1538 |
| MSG_EXECUTE_RAILED_TRANSPORT | onExecuteRailedTransport | none | 610 | 1566 |
| MSG_COMBATDROP_AT_LOCATION | onCombatdropAtLocation | 0:location | 473 | 1033 |
| MSG_COMBATDROP_AT_OBJECT | onCombatdropAtObject | 0:objectID | 468 | 1009 |
| MSG_DO_ATTACK_OBJECT | onDoAttackObject | 0:objectID | 650 | 1716 |
| MSG_DO_FORCE_ATTACK_OBJECT | onDoForceAttackObject | 0:objectID | 655 | 1733 |
| MSG_DO_FORCE_ATTACK_GROUND | onDoForceAttackGround | 0:location | 660 | 1750 |
| MSG_GET_REPAIRED | onGetRepaired | 0:objectID | 620 | 1587 |
| MSG_GET_HEALED | onGetHealed | 0:objectID | 630 | 1617 |
| MSG_DO_REPAIR | onDoRepair | 0:objectID | 635 | 1632 |
| MSG_RESUME_CONSTRUCTION | onResumeConstruction | 0:objectID | 640 | 1650 |
| MSG_ENTER | onEnter | 1:objectID | 595 | 1487 |
| MSG_DOCK | onDock | 0:objectID | 625 | 1602 |
| MSG_DO_MOVETO | onDoMoveto | 0:location | 530 | 1331 |
| MSG_DO_ATTACKMOVETO | onDoAttackmoveto | 0:location | 518 | 1305 |
| MSG_DO_FORCEMOVETO | onDoForcemoveto | 0:location | 523 | 1318 |
| MSG_ADD_WAYPOINT | onAddWaypoint | 0:location | 535 | 1345 |
| MSG_DO_GUARD_POSITION | onDoGuardPosition | 0:location, 1:integer | 540 | 1359 |
| MSG_DO_GUARD_OBJECT | onDoGuardObject | 0:objectID, 1:integer | 545 | 1371 |
| MSG_DO_STOP | onDoStop | none | 550 | 1386 |
| MSG_DO_SCATTER | onDoScatter | none | 555 | 1396 |
| MSG_INTERNET_HACK | onInternetHack | 0:objectID | 615 | 1575 |
| MSG_DO_CHEER | onDoCheer | none | 570 | 1426 |
| MSG_TOGGLE_OVERCHARGE | onToggleOvercharge | none | 701 | 1985 |
| MSG_SWITCH_WEAPONS | onDoSwitchWeapons | 0:integer | 483 | 1077 |
| MSG_DO_SPECIAL_POWER_OVERRIDE_DESTINATION | onDoSpecialPowerOverrideDestination | 0:location, 1:integer, 2:objectID | 645 | 1672 |
| MSG_DO_SALVAGE | onDoMoveto | 0:location | 529 | 1331 |
| MSG_CLEAR_INGAME_POPUP_MESSAGE | onClearIngamePopupMessage | none | 565 | 1416 |
| MSG_PLACE_BEACON | onPlaceBeacon | 0:location | 746 | 2078 |
| MSG_REMOVE_BEACON | onRemoveBeacon | none | 751 | 2177 |
| MSG_SET_BEACON_TEXT | onSetBeaconText | VARARGS, i:wChar | 756 | 2243 |
| MSG_SET_REPLAY_CAMERA | onSetReplayCamera | 0:location, 1:real, 2:real, 3:real, 4:integer, 5:pixel, VARARGS, 6:location, 7:location | 766 | 2317 |
| MSG_SELF_DESTRUCT | onSelfDestruct | 0:boolean | 761 | 2274 |
| MSG_CREATE_FORMATION | onCreateFormation | none | 560 | 1406 |
| MSG_LOGIC_CRC | onLogicCrc | 0:integer, VARARGS | 813 | 2397 |
| MSG_SET_MINE_CLEARING_DETAIL | onSetMineClearingDetail | none | 488 | 1088 |
| MSG_ENABLE_RETALIATION_MODE | onEnableRetaliationMode | 0:integer, 1:boolean, 0:boolean | 493 | 1098 |
| MSG_DEBUG_KILL_SELECTION | onDebugKillSelection | none | 578 | 1439 |
| MSG_DEBUG_HURT_OBJECT | onDebugHurtObject | 0:objectID | 583 | 1458 |
| MSG_DEBUG_KILL_OBJECT | onDebugKillObject | 0:objectID | 588 | 1474 |
