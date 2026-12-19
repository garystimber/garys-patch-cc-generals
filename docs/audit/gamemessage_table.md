| Message | Arguments read (getArgument index -> type) | What it does (<=10 words) | Validation needed | Dispatch line |
|---|---|---|---|---|
| MSG_CREATE_SELECTED_GROUP | arg0 -> boolean (createNewGroup), arg1..N -> objectID | Creates selection group from object list | owns-units | 727 |
| MSG_CREATE_SELECTED_GROUP_NO_SOUND | arg0 -> boolean (createNewGroup), arg1..N -> objectID | Creates selection group (no sound) | owns-units | 726 |
| MSG_DESTROY_SELECTED_GROUP | ? (no args read in handler) | Clears selected AI group pointer | none | 737 |
| MSG_REMOVE_FROM_SELECTED_GROUP | arg0..N -> objectID | Removes objects from selection group | owns-units | 732 |
| MSG_SELECTED_GROUP_COMMAND | ? (dispatched to multiple handlers) | Routes command to selected group | ? | 742 |
| MSG_CREATE_TEAM0 | ? (shared handler) | Creates team 0 | ? | 771 |
| MSG_CREATE_TEAM1 | ? (shared handler) | Creates team 1 | ? | 772 |
| MSG_CREATE_TEAM2 | ? (shared handler) | Creates team 2 | ? | 773 |
| MSG_CREATE_TEAM3 | ? (shared handler) | Creates team 3 | ? | 774 |
| MSG_CREATE_TEAM4 | ? (shared handler) | Creates team 4 | ? | 775 |
| MSG_CREATE_TEAM5 | ? (shared handler) | Creates team 5 | ? | 776 |
| MSG_CREATE_TEAM6 | ? (shared handler) | Creates team 6 | ? | 777 |
| MSG_CREATE_TEAM7 | ? (shared handler) | Creates team 7 | ? | 778 |
| MSG_CREATE_TEAM8 | ? (shared handler) | Creates team 8 | ? | 779 |
| MSG_CREATE_TEAM9 | ? (shared handler) | Creates team 9 | ? | 7780 |
| MSG_SELECT_TEAM0 | ? (shared handler) | Selects team 0 | ? | 785 |
| MSG_SELECT_TEAM1 | ? (shared handler) | Selects team 1 | ? | 786 |
| MSG_SELECT_TEAM2 | ? (shared handler) | Selects team 2 | ? | 787 |
| MSG_SELECT_TEAM3 | ? (shared handler) | Selects team 3 | ? | 788 |
| MSG_SELECT_TEAM4 | ? (shared handler) | Selects team 4 | ? | 789 |
| MSG_SELECT_TEAM5 | ? (shared handler) | Selects team 5 | ? | 790 |
| MSG_SELECT_TEAM6 | ? (shared handler) | Selects team 6 | ? | 791 |
| MSG_SELECT_TEAM7 | ? (shared handler) | Selects team 7 | ? | 792 |
| MSG_SELECT_TEAM8 | ? (shared handler) | Selects team 8 | ? | 793 |
| MSG_SELECT_TEAM9 | ? (shared handler) | Selects team 9 | ? | 794 |
| MSG_ADD_TEAM0 | ? (shared handler) | Adds to team 0 | ? | 799 |
| MSG_ADD_TEAM1 | ? (shared handler) | Adds to team 1 | ? | 800 |
| MSG_ADD_TEAM2 | ? (shared handler) | Adds to team 2 | ? | 801 |
| MSG_ADD_TEAM3 | ? (shared handler) | Adds to team 3 | ? | 802 |
| MSG_ADD_TEAM4 | ? (shared handler) | Adds to team 4 | ? | 803 |
| MSG_ADD_TEAM5 | ? (shared handler) | Adds to team 5 | ? | 804 |
| MSG_ADD_TEAM6 | ? (shared handler) | Adds to team 6 | ? | 805 |
| MSG_ADD_TEAM7 | ? (shared handler) | Adds to team 7 | ? | 806 |
| MSG_ADD_TEAM8 | ? (shared handler) | Adds to team 8 | ? | 807 |
| MSG_ADD_TEAM9 | ? (shared handler) | Adds to team 9 | ? | 808 |
| MSG_DO_WEAPON | arg0 -> integer (weaponSlot), arg1 -> integer (maxShotsToFire) | Fires weapon at enemy target | owns-units | 463 |
| MSG_DO_WEAPON_AT_LOCATION | arg0 -> integer (weaponSlot), arg1 -> location, arg2 -> integer (maxShotsToFire) | Fires weapon at location | owns-units | 498 |
| MSG_DO_WEAPON_AT_OBJECT | arg0 -> objectID, arg1 -> integer (weaponSlot), arg2 -> integer (maxShotsToFire) | Fires weapon at target object | owns-units, target-visible | 478 |
| MSG_DO_SPECIAL_POWER | arg0 -> integer (specialPowerID), arg1 -> integer (options) | Activates special power | owns-units, cooldown-ready | 503 |
| MSG_DO_SPECIAL_POWER_AT_LOCATION | ? (similar to MSG_DO_SPECIAL_POWER) | Activates special power at location | owns-units, cooldown-ready | 508 |
| MSG_DO_SPECIAL_POWER_AT_OBJECT | arg0 -> objectID, arg1 -> integer (specialPowerID), arg2 -> integer (options) | Activates special power at object | owns-units, target-visible, cooldown-ready | 513 |
| MSG_SET_RALLY_POINT | ? (dispatches to selected group) | Sets rally point for selection | owns-units | 458 |
| MSG_PURCHASE_SCIENCE | ? (dispatches to player) | Purchases science upgrade | has-money, has-prereq | 818 |
| MSG_QUEUE_UPGRADE | arg1 -> integer (upgrade key) | Queues upgrade for production | has-money, has-prereq | 665 |
| MSG_CANCEL_UPGRADE | arg0 -> integer (upgrade key) | Cancels queued upgrade | owns-units, has-money | 670 |
| MSG_QUEUE_UNIT_CREATE | arg0 -> integer (template ID), arg1 -> integer (productionID) | Queues unit production | has-money, has-prereq | 675 |
| MSG_CANCEL_UNIT_CREATE | arg0 -> integer (productionID) | Cancels unit production | owns-units | 680 |
| MSG_DOZER_CONSTRUCT | arg0 -> integer (template ID), arg1 -> location, arg2 -> real (angle) | Places building structure | has-money, position-legal | 685 |
| MSG_DOZER_CONSTRUCT_LINE | arg0 -> integer (template ID), arg1 -> location, arg2 -> real (angle), arg3 -> location (line end) | Places building line | has-money, position-legal | 686 |
| MSG_DOZER_CANCEL_CONSTRUCT | ? (uses selected group) | Cancels building construction | owns-units | 691 |
