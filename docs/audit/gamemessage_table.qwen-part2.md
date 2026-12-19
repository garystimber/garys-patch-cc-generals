| Message | Arguments read (getArgument index -> type) | What it does (<=10 words) | Validation needed | Dispatch line |
|---------|---------------------------------------------|-----------------------------|------------------|---------------|
| MSG_SELL | none | group sell selected objects | owns-units | 696 |
| MSG_EXIT | arg0 -> objectID | remove object from world | owns-units, target-visible | 600 |
| MSG_EVACUATE | none | evacuate selected units | owns-units, position-legal | 605 |
| MSG_EXECUTE_RAILED_TRANSPORT | none | execute railed transport command | owns-units | 610 |
| MSG_COMBATDROP_AT_LOCATION | arg0 -> location(Coord3D) | combat drop at location | owns-units, position-legal | 473 |
| MSG_COMBATDROP_AT_OBJECT | arg0 -> objectID | combat drop at object | owns-units, target-visible | 468 |
| MSG_DO_ATTACK_OBJECT | arg0 -> objectID | attack target object | owns-units, target-visible | 650 |
| MSG_DO_FORCE_ATTACK_OBJECT | arg0 -> objectID | force attack target object | owns-units, target-visible | 655 |
| MSG_DO_FORCE_ATTACK_GROUND | arg0 -> location(Coord3D) | force attack ground location | owns-units, position-legal | 660 |
| MSG_GET_REPAIRED | arg0 -> objectID | object repaired complete | owns-units | 620 |
| MSG_GET_HEALED | arg0 -> objectID | object healed complete | owns-units | 630 |
| MSG_DO_REPAIR | arg0 -> objectID | repair target object | owns-units, target-visible | 635 |
| MSG_RESUME_CONSTRUCTION | arg0 -> objectID | resume paused construction | owns-units, target-visible | 640 |
| MSG_ENTER | arg1 -> objectID | enter transport/object | owns-units, target-visible | 595 |
| MSG_DOCK | arg0 -> objectID | dock at object | owns-units, target-visible | 625 |
| MSG_DO_MOVETO | arg0 -> location(Coord3D) | move to location | owns-units, position-legal | 530 |
| MSG_DO_ATTACKMOVETO | arg0 -> location(Coord3D) | attack-move to location | owns-units, position-legal | 518 |
| MSG_DO_FORCEMOVETO | arg0 -> location(Coord3D) | force move to location | owns-units, position-legal | 523 |
| MSG_ADD_WAYPOINT | arg0 -> location(Coord3D) | add waypoint to path | owns-units, position-legal | 535 |
| MSG_DO_GUARD_POSITION | arg0 -> location(Coord3D), arg1 -> integer(GuardMode) | guard position | owns-units, position-legal | 540 |
| MSG_DO_GUARD_OBJECT | arg0 -> objectID, arg1 -> integer(GuardMode) | guard target object | owns-units, target-visible | 545 |
| MSG_DO_STOP | none | stop selected units | owns-units | 550 |
| MSG_DO_SCATTER | none | scatter selected units | owns-units | 555 |
| MSG_INTERNET_HACK | none | hack internet (cheat/debug) | none | 615 |
| MSG_DO_CHEER | none | units cheer | owns-units | 570 |
| MSG_TOGGLE_OVERCHARGE | none | toggle overcharge mode | owns-units | 701 |
| MSG_SWITCH_WEAPONS | arg0 -> integer(WeaponSlotType) | switch weapon slot | owns-units | 483 |
| MSG_DO_SPECIAL_POWER_OVERRIDE_DESTINATION | arg0 -> location(Coord3D), arg1 -> integer(SpecialPowerType), arg2 -> objectID(sourceID) | override special power destination | owns-units, position-legal | 645 |
| MSG_DO_SALVAGE | arg0 -> location(Coord3D) | salvage at location | owns-units, position-legal | 529 |
| MSG_CLEAR_INGAME_POPUP_MESSAGE | none | clear popup message | none | 565 |
| MSG_PLACE_BEACON | arg0 -> location(Coord3D) | place beacon marker | owns-units, position-legal | 746 |
| MSG_REMOVE_BEACON | arg0 -> integer | remove beacon by index | owns-units | 751 |
| MSG_SET_BEACON_TEXT | arg0 -> integer, arg1 -> string | set beacon text | owns-units | 756 |
| MSG_SET_REPLAY_CAMERA | arg0 -> location(Coord3D), arg1 -> float | set replay camera position | none | 766 |
| MSG_SELF_DESTRUCT | arg0 -> objectID | self destruct object | owns-units | 761 |
| MSG_CREATE_FORMATION | none | create formation group | owns-units | 560 |
| MSG_LOGIC_CRC | arg0 -> unsigned int(CRC) | logic CRC checksum | none | 813 |
| MSG_SET_MINE_CLEARING_DETAIL | none | set mine clearing detail | owns-units | 488 |
| MSG_ENABLE_RETALIATION_MODE | arg0 -> boolean(playerIndex), arg1 -> boolean | set retaliation mode | none | 493 |
| MSG_DEBUG_KILL_SELECTION | none | debug kill selection | owns-units | 578 |
| MSG_DEBUG_HURT_OBJECT | arg0 -> objectID | debug hurt object | target-visible | 583 |
| MSG_DEBUG_KILL_OBJECT | arg0 -> objectID | debug kill object | target-visible | 588 |
| MSG_CREATE_SELECTED_GROUP | none | create selected group | owns-units | 727 |
| MSG_CREATE_SELECTED_GROUP_NO_SOUND | none | create selected group silently | owns-units | 726 |
| MSG_DESTROY_SELECTED_GROUP | none | destroy selected group | owns-units | 737 |
| MSG_REMOVE_FROM_SELECTED_GROUP | none | remove from selected group | owns-units | 732 |
| MSG_SELECTED_GROUP_COMMAND | none | selected group command | owns-units | 742 |
| MSG_CREATE_TEAM0 | none | create team 0 | owns-units | 771 |
| MSG_CREATE_TEAM1 | none | create team 1 | owns-units | 772 |
| MSG_CREATE_TEAM2 | none | create team 2 | owns-units | 773 |
| MSG_CREATE_TEAM3 | none | create team 3 | owns-units | 774 |
| MSG_CREATE_TEAM4 | none | create team 4 | owns-units | 775 |
| MSG_CREATE_TEAM5 | none | create team 5 | owns-units | 776 |
| MSG_CREATE_TEAM6 | none | create team 6 | owns-units | 777 |
| MSG_CREATE_TEAM7 | none | create team 7 | owns-units | 778 |
| MSG_CREATE_TEAM8 | none | create team 8 | owns-units | 779 |
| MSG_CREATE_TEAM9 | none | create team 9 | owns-units | 780 |
| MSG_SELECT_TEAM0 | none | select team 0 | owns-units | 785 |
| MSG_SELECT_TEAM1 | none | select team 1 | owns-units | 786 |
| MSG_SELECT_TEAM2 | none | select team 2 | owns-units | 787 |
| MSG_SELECT_TEAM3 | none | select team 3 | owns-units | 788 |
| MSG_SELECT_TEAM4 | none | select team 4 | owns-units | 789 |
| MSG_SELECT_TEAM5 | none | select team 5 | owns-units | 790 |
| MSG_SELECT_TEAM6 | none | select team 6 | owns-units | 791 |
| MSG_SELECT_TEAM7 | none | select team 7 | owns-units | 792 |
| MSG_SELECT_TEAM8 | none | select team 8 | owns-units | 793 |
| MSG_SELECT_TEAM9 | none | select team 9 | owns-units | 794 |
| MSG_ADD_TEAM0 | none | add to team 0 | owns-units | 799 |
| MSG_ADD_TEAM1 | none | add to team 1 | owns-units | 800 |
| MSG_ADD_TEAM2 | none | add to team 2 | owns-units | 801 |
| MSG_ADD_TEAM3 | none | add to team 3 | owns-units | 802 |
| MSG_ADD_TEAM4 | none | add to team 4 | owns-units | 803 |
| MSG_ADD_TEAM5 | none | add to team 5 | owns-units | 804 |
| MSG_ADD_TEAM6 | none | add to team 6 | owns-units | 805 |
| MSG_ADD_TEAM7 | none | add to team 7 | owns-units | 806 |
| MSG_ADD_TEAM8 | none | add to team 8 | owns-units | 807 |
| MSG_ADD_TEAM9 | none | add to team 9 | owns-units | 808 |
| MSG_PURCHASE_SCIENCE | none | purchase science upgrade | has-money, has-prereq | 818 |
| MSG_QUEUE_UPGRADE | arg1 -> integer(upgradeKey) | queue upgrade | has-money, has-prereq | 665 |
| MSG_CANCEL_UPGRADE | arg0 -> integer(upgradeKey) | cancel queued upgrade | owns-units | 670 |
| MSG_QUEUE_UNIT_CREATE | arg0 -> integer(ThingTemplate), arg1 -> integer(ProductionID) | queue unit production | has-money | 675 |
| MSG_CANCEL_UNIT_CREATE | arg0 -> integer(ProductionID) | cancel unit production | owns-units | 680 |
| MSG_DOZER_CONSTRUCT | arg0 -> integer(ThingTemplate), arg1 -> location, arg2 -> real(angle) | place structure | has-money, position-legal | 685 |
| MSG_DOZER_CONSTRUCT_LINE | arg0 -> integer(ThingTemplate), arg1 -> location, arg2 -> real, arg3 -> location | place structure line | has-money, position-legal | 686 |
| MSG_DOZER_CANCEL_CONSTRUCT | none | cancel structure construction | owns-units | 691 |
| MSG_DO_WEAPON | none | attack with selected weapon | owns-units, target-visible | 463 |
| MSG_DO_WEAPON_AT_LOCATION | arg0 -> location(Coord3D) | attack at location | owns-units, position-legal | 498 |
| MSG_DO_WEAPON_AT_OBJECT | arg0 -> objectID | attack at object | owns-units, target-visible | 478 |
| MSG_DO_SPECIAL_POWER | none | activate special power | ? | 503 |
| MSG_DO_SPECIAL_POWER_AT_LOCATION | arg0 -> location(Coord3D) | special power at location | position-legal | 508 |
| MSG_DO_SPECIAL_POWER_AT_OBJECT | arg0 -> objectID | special power at object | target-visible | 513 |
| MSG_SET_RALLY_POINT | arg0 -> objectID, arg1 -> location(Coord3D) | set rally point | owns-units, position-legal | 458 |
| MSG_BEGIN_PATH_BUILD | none | begin path construction | owns-units | ? |
| MSG_END_PATH_BUILD | none | end path construction | owns-units | ? |
| MSG_DO_RETURN_TO_PRISON | arg0 -> objectID | return unit to prison | owns-units | ? |
| MSG_PICK_UP_PRISONER | arg0 -> objectID | pick up prisoner | owns-units | ? |