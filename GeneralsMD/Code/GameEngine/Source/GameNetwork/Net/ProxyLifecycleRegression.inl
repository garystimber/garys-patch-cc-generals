// Included inside namespace Net. Never used in a connected session.
bool ClientSnapshotApplier::runLifecycleRegression()
{
    const auto* aircraft=TheThingFactory->findTemplate("AmericaVehicleComanche",FALSE);
    const auto* transport=TheThingFactory->findTemplate("AmericaVehicleChinook",FALSE);
    Player* owner=ThePlayerList->getPlayerFromSlotIndex(1);
    if (!aircraft || !transport || !owner || !m_proxies.empty()) return false;
    const auto baseline=TheGameLogic->getObjectCount();
    const Player* local=ThePlayerList->getPlayerFromSlotIndex(0);
    if (!local) return false;
    const int viewer=local->getPlayerIndex();
    // Native selection-based actions send no target. Test admission, not simulation effects.
    CommandValidator validator;
    const GameMessage::Type actions[]={
        GameMessage::MSG_INTERNET_HACK, GameMessage::MSG_EVACUATE,
        GameMessage::MSG_DO_STOP, GameMessage::MSG_DO_SCATTER, GameMessage::MSG_DO_CHEER,
        GameMessage::MSG_CREATE_FORMATION, GameMessage::MSG_SELL, GameMessage::MSG_TOGGLE_OVERCHARGE,
        GameMessage::MSG_DOZER_CANCEL_CONSTRUCT, GameMessage::MSG_EXECUTE_RAILED_TRANSPORT,
        GameMessage::MSG_SET_MINE_CLEARING_DETAIL, GameMessage::MSG_REMOVE_BEACON,
        GameMessage::MSG_DESTROY_SELECTED_GROUP, GameMessage::MSG_SELECTED_GROUP_COMMAND
    };
    for (auto action : actions) {
        UserCmd cmd{};
        cmd.msgType=static_cast<uint16_t>(action);
        const auto result=validator.validate(viewer,cmd,1.0);
        if (!result.accepted) {
            printf("[ProxyTest] selection action %u rejected: %s\n",unsigned(action),result.reason.c_str());
            return false;
        }
        cmd.args.emplace_back();
        if (validator.validate(viewer,cmd,1.0).reasonCode!=RejectReason::InvalidArgs) return false;
    }
    printf("[ProxyTest] selection actions PASS\n");
    for (unsigned cycle=0;cycle<64;++cycle) {
        const unsigned tick=100+cycle*10;
        NetObjectState s{};
        s.objectID=10000+cycle;
        const auto id=static_cast<ObjectID>(s.objectID);
        if (TheGameLogic->findObjectByID(id)) return false;
        s.templateID=(cycle%2 ? transport : aircraft)->getTemplateID();
        s.ownerPlayerIndex=owner->getPlayerIndex();
        s.posX=quantizePosXY(1100); s.posY=quantizePosXY(700); s.posZ=quantizePosZ(160);
        s.maxHealth=s.health=quantizeHealth(100); s.constructionPercent=CONSTRUCTION_MAX;
        auto apply=[&](unsigned frame,bool present) {
            m_renderFrame=frame;
            m_recentOrigins.expire(frame);
            std::vector<NetObjectState> snapshot;
            if (present) snapshot.push_back(s);
            applyObjects(snapshot,frame,viewer);
        };
        printf("[ProxyTest] cycle=%u template=%u create\n",cycle,unsigned(s.templateID)); fflush(stdout);
        apply(tick,true);
        auto* obj=TheGameLogic->findObjectByID(id);
        if (!obj || !obj->getDrawable() || m_proxies.size()!=1) return false;
        s.posX=quantizePosXY(1120); s.health=0;
        if (cycle%4==2) s.statusBits=1ull<<OBJECT_STATUS_DESTROYED;
        apply(tick+2,true);
        const bool pending=cycle%8==5;
        const bool changeTemplate=cycle%4==1;
        if (pending) TheGameLogic->destroyObject(obj);
        if (changeTemplate) {
            if (!pending) s.templateID=aircraft->getTemplateID();
            s.posX=quantizePosXY(1250); s.health=s.maxHealth;
        }
        apply(tick+4,changeTemplate);
        RenderPose p{};
        if (!eventOrigin(s.objectID,tick+1,p) || std::fabs(p.x-1110.f)>.01f) return false;
        AudioEventRTS audio;
        Coord3D position;
        position.x=p.x; position.y=p.y; position.z=p.z;
        audio.setPosition(&position);
        position.x=0.f;
        if (cycle%4==3 || changeTemplate) {
            // Reappear before deferred destruction, with a new history for the same id.
            if (!changeTemplate) {
                s.health=s.maxHealth; s.posX=quantizePosXY(1250);
                apply(tick+6,true);
            }
            TheGameLogic->processDestroyList();
            auto* replacement=TheGameLogic->findObjectByID(id);
            if (!replacement || replacement==obj || replacement->isDestroyed()) return false;
            if (!eventOrigin(s.objectID,tick+1,p) || std::fabs(p.x-1110.f)>.01f) {
                printf("[ProxyTest] wrong old event origin: %.1f\n",p.x);return false;
            }
            apply(tick+8,false);
        }
        TheGameLogic->processDestroyList();
        if (TheGameLogic->findObjectByID(id) || !m_proxies.empty() || TheGameLogic->getObjectCount()!=baseline) {
            printf("[ProxyTest] teardown mismatch cycle=%u baseline=%u count=%u stillMapped=%d\n",cycle,unsigned(baseline),unsigned(TheGameLogic->getObjectCount()),int(TheGameLogic->findObjectByID(id)!=nullptr));
            return false;
        }
        if (!eventOrigin(s.objectID,tick+1,p) || std::fabs(p.x-1110.f)>.01f) return false;
        if (!audio.getPosition() || std::fabs(audio.getPosition()->x-1110.f)>.01f) return false;
        m_recentOrigins.expire(tick+40);
        if (eventOrigin(s.objectID,tick+1,p)) return false;
    }
    const auto* rider=TheThingFactory->findTemplate("AmericaInfantryRanger",FALSE);
    if (!rider) return false;
    NetObjectState bus{};
    bus.objectID=11000; bus.templateID=transport->getTemplateID();
    bus.ownerPlayerIndex=owner->getPlayerIndex();
    bus.posX=quantizePosXY(1100); bus.posY=quantizePosXY(700); bus.posZ=quantizePosZ(40);
    bus.maxHealth=bus.health=quantizeHealth(100); bus.constructionPercent=CONSTRUCTION_MAX;
    auto a=bus; a.objectID++; a.templateID=rider->getTemplateID(); a.containedBy=bus.objectID;
    auto b=a; b.objectID++;
    const int me=bus.ownerPlayerIndex;
    auto check=[&](std::vector<uint32_t> expected) {
        std::vector<uint32_t> actual;
        const int n=passengers(bus.objectID,[](Object* p,void* out){
            static_cast<std::vector<uint32_t>*>(out)->push_back(p->getID());
        },&actual);
        return n==int(expected.size()) && actual==expected;
    };
    applyObjects({b,a,bus},810,me);
    auto* first=TheGameLogic->findObjectByID(static_cast<ObjectID>(a.objectID));
    if (!check({a.objectID,b.objectID}) || !first || first->getContainedBy() ||
        !first->getDrawable() || !first->getDrawable()->isDrawableEffectivelyHidden()) return false;
    a.containedBy=0;
    applyObjects({bus,a,b},812,me);
    if (!check({b.objectID}) || first->getDrawable()->isDrawableEffectivelyHidden()) return false;
    a.containedBy=bus.objectID; b.containedBy=0;
    applyObjects({bus,a,b},814,me);
    if (!check({a.objectID})) return false;
    applyObjects({bus,a,b},816,viewer);
    if (!check({})) return false;
    bus.isGhost=true;
    applyObjects({bus,a},818,me);
    if (!check({})) return false;
    applyObjects({a},820,me);
    if (!m_passengers.empty()) return false;
    applyObjects({},822,me);
    TheGameLogic->processDestroyList();
    if (!m_proxies.empty() || TheGameLogic->getObjectCount()!=baseline) return false;
    printf("[ProxyTest] passengers PASS\n");
    const auto* dock = TheThingFactory->findTemplate("SupplyDock", FALSE);
    if (!dock) return false;
    static const NameKeyType warehouseKey = NAMEKEY("SupplyWarehouseDockUpdate");
    NetObjectState depot{};
    depot.objectID = 11100; depot.templateID = dock->getTemplateID();
    depot.ownerPlayerIndex = ThePlayerList->getNeutralPlayer() ? ThePlayerList->getNeutralPlayer()->getPlayerIndex() : 0;
    depot.posX = quantizePosXY(900); depot.posY = quantizePosXY(500); depot.posZ = quantizePosZ(40);
    depot.maxHealth = depot.health = quantizeHealth(1000); depot.constructionPercent = CONSTRUCTION_MAX;
    depot.supplyBoxes = 320;
    applyObjects({depot}, 830, viewer);
    auto* dockObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(depot.objectID));
    auto* wh = dockObj ? static_cast<SupplyWarehouseDockUpdate*>(dockObj->findUpdateModule(warehouseKey)) : nullptr;
    if (!wh || wh->getBoxesStored() != 320) return false;
    depot.supplyBoxes = 0;
    applyObjects({depot}, 832, viewer);
    if (wh->getBoxesStored() != 0) return false;
    depot.isGhost = true;
    depot.supplyBoxes = 50;
    applyObjects({depot}, 834, viewer);
    if (wh->getBoxesStored() != 0) return false; // ghost stays frozen at last seen count
    depot.isGhost = false;
    applyObjects({depot}, 836, viewer);
    if (wh->getBoxesStored() != 50) return false;
    applyObjects({}, 838, viewer);
    TheGameLogic->processDestroyList();
    if (!m_proxies.empty() || TheGameLogic->getObjectCount() != baseline) return false;
    printf("[ProxyTest] supply mirror PASS\n");

    // Proxy containment selection, idle worker resolution, hero container walk, and control group mirror/validation.
    const auto* workerTpl = TheThingFactory->findTemplate("GLAInfantryWorker", FALSE);
    const auto* heroTpl = TheThingFactory->findTemplate("AmericaInfantryColonelBurton", FALSE);
    Player* localMut = ThePlayerList->getPlayerFromSlotIndex(0);
    auto failAt = [](const char* step) { printf("[ProxyTest] selection & teams FAIL at %s\n", step); fflush(stdout); return false; };
    if (!workerTpl || !heroTpl || !localMut) return failAt("templates");
    NetObjectState ownBus{};
    ownBus.objectID = 11200; ownBus.templateID = transport->getTemplateID();
    ownBus.ownerPlayerIndex = static_cast<uint8_t>(viewer);
    ownBus.posX = quantizePosXY(1000); ownBus.posY = quantizePosXY(600); ownBus.posZ = quantizePosZ(40);
    ownBus.maxHealth = ownBus.health = quantizeHealth(200); ownBus.constructionPercent = CONSTRUCTION_MAX;
    NetObjectState ownWorker = ownBus;
    ownWorker.objectID = 11201; ownWorker.templateID = workerTpl->getTemplateID();
    ownWorker.containedBy = ownBus.objectID;
    NetObjectState ownHero = ownBus;
    ownHero.objectID = 11202; ownHero.templateID = heroTpl->getTemplateID();
    ownHero.containedBy = 0;
    NetObjectState enemyUnit = ownBus;
    enemyUnit.objectID = 11203; enemyUnit.templateID = rider->getTemplateID();
    enemyUnit.ownerPlayerIndex = owner->getPlayerIndex();
    applyObjects({ownBus, ownWorker, ownHero, enemyUnit}, 840, viewer);
    Object* ownBusObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(ownBus.objectID));
    Object* ownWorkerObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(ownWorker.objectID));
    Object* ownHeroObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(ownHero.objectID));
    if (!ownBusObj || !ownWorkerObj || !ownHeroObj) return failAt("spawn");
    if (ownWorkerObj->getContainedBy() != nullptr) return failAt("native_contain");
    if (!isDisplayContained(ownWorkerObj) || isDisplayContained(ownBusObj) || isDisplayContained(ownHeroObj)) return failAt("isDisplayContained");
    if (displayContainerOf(ownWorkerObj) != ownBusObj || topDisplayContainerOf(ownWorkerObj) != ownBusObj) return failAt("containerOf");
    if (topDisplayContainerOf(ownHeroObj) != ownHeroObj) return failAt("hero_top");
    std::list<Object*> idleList;
    idleList.push_back(ownWorkerObj);
    const std::vector<Object*> resolvedIdle = InGameUI::getUniqueIdleWorkers(idleList);
    if (resolvedIdle.size() != 1 || resolvedIdle[0] != ownBusObj) return failAt("idle_workers");

    // Control group validator (MSG_CREATE_TEAM1): 0 args clears, mixed args strips enemy, enemy-only rejects, bad arg type rejects.
    {
        UserCmd clearCmd{};
        clearCmd.msgType = static_cast<uint16_t>(GameMessage::MSG_CREATE_TEAM1);
        if (!validator.validate(viewer, clearCmd, 2.0).accepted) return failAt("val_clear");

        UserCmd mixedCmd = clearCmd;
        mixedCmd.args.push_back(UserCmdArg::makeObjectID(ownBus.objectID));
        mixedCmd.args.push_back(UserCmdArg::makeObjectID(enemyUnit.objectID));
        const auto mixedRes = validator.validate(viewer, mixedCmd, 2.1);
        if (!mixedRes.accepted || mixedRes.sanitizedCmd.args.size() != 1 ||
            mixedRes.sanitizedCmd.args[0].data.objectID != ownBus.objectID) return failAt("val_mixed");

        UserCmd enemyOnly = clearCmd;
        enemyOnly.args.push_back(UserCmdArg::makeObjectID(enemyUnit.objectID));
        if (validator.validate(viewer, enemyOnly, 2.2).reasonCode != RejectReason::Unauthorized) return failAt("val_enemy");

        UserCmd badType = clearCmd;
        badType.args.push_back(UserCmdArg::makeInt(42));
        if (validator.validate(viewer, badType, 2.3).reasonCode != RejectReason::InvalidArgs) return failAt("val_type");
    }

    // Control group client mirror: squad holds bus+hero; once hero boards bus, Squad::getLiveObjects skips contained hero.
    {
        GameMessage* teamMsg = newInstance(GameMessage)(GameMessage::MSG_CREATE_TEAM1);
        teamMsg->appendObjectIDArgument(ownBusObj->getID());
        teamMsg->appendObjectIDArgument(ownHeroObj->getID());
        localMut->processCreateTeamGameMessage(1, teamMsg);
        deleteInstance(teamMsg);
        Squad* sq = localMut->getHotkeySquad(1);
        if (!sq || localMut->getSquadNumberForObject(ownHeroObj) != 1) return failAt("squad_assign");
        if (sq->getLiveObjects().size() != 2) return failAt("squad_live2");

        ownHero.containedBy = ownBus.objectID;
        applyObjects({ownBus, ownWorker, ownHero, enemyUnit}, 842, viewer);
        if (!isDisplayContained(ownHeroObj) || topDisplayContainerOf(ownHeroObj) != ownBusObj) return failAt("hero_board");
        const VecObjectPtr& liveAfterBoard = sq->getLiveObjects();
        if (liveAfterBoard.size() != 1 || liveAfterBoard[0] != ownBusObj) return failAt("squad_after_board");

        // Ghosted or missing parent must never fall back to selecting the hidden contained unit.
        ownBus.isGhost = true;
        applyObjects({ownBus, ownWorker, ownHero, enemyUnit}, 844, viewer);
        if (!isDisplayContained(ownWorkerObj) || displayContainerOf(ownWorkerObj) != nullptr || topDisplayContainerOf(ownWorkerObj) != nullptr) return failAt("ghost_parent");
        if (!InGameUI::getUniqueIdleWorkers(idleList).empty()) return failAt("ghost_idle");

        applyObjects({ownWorker, ownHero}, 846, viewer);
        if (!isDisplayContained(ownHeroObj) || topDisplayContainerOf(ownHeroObj) != nullptr) return failAt("missing_parent");

        sq->clearSquad();
    }
    applyObjects({}, 848, viewer);
    TheGameLogic->processDestroyList();
    if (!m_proxies.empty() || TheGameLogic->getObjectCount() != baseline) return failAt("teardown");
    printf("[ProxyTest] selection & teams PASS\n");

    // Audit regressions: GLA Tunnel Network shared inventory, Overlord portable upgrade exclusion,
    // ghost ModelConditionFlags, power brownout reconciliation, and side-effect-free player upgrades.
    {
        const auto* tunnelTpl = TheThingFactory->findTemplate("GLATunnelNetwork", FALSE);
        const auto* tankTpl = TheThingFactory->findTemplate("GLATankScorpion", FALSE);
        const auto* overlordTpl = TheThingFactory->findTemplate("ChinaTankOverlord", FALSE);
        const auto* gatlingTpl = TheThingFactory->findTemplate("ChinaTankOverlordGattlingCannon", FALSE);
        const auto* patriotTpl = TheThingFactory->findTemplate("AmericaPatriotBattery", FALSE);
        if (!tunnelTpl || !tankTpl || !overlordTpl || !gatlingTpl || !patriotTpl) return failAt("audit_templates");

        NetObjectState t1{};
        t1.objectID = 11300; t1.templateID = tunnelTpl->getTemplateID();
        t1.ownerPlayerIndex = static_cast<uint8_t>(viewer);
        t1.posX = quantizePosXY(900); t1.posY = quantizePosXY(600); t1.posZ = quantizePosZ(40);
        t1.maxHealth = t1.health = quantizeHealth(400); t1.constructionPercent = CONSTRUCTION_MAX;
        NetObjectState t2 = t1; t2.objectID = 11301; t2.posX = quantizePosXY(1300);
        NetObjectState scorp = t1; scorp.objectID = 11302; scorp.templateID = tankTpl->getTemplateID(); scorp.containedBy = t1.objectID;
        NetObjectState ovl = t1; ovl.objectID = 11303; ovl.templateID = overlordTpl->getTemplateID(); ovl.posX = quantizePosXY(1100);
        NetObjectState gat = t1; gat.objectID = 11304; gat.templateID = gatlingTpl->getTemplateID(); gat.containedBy = ovl.objectID;
        NetObjectState ghostPat = t1; ghostPat.objectID = 11305; ghostPat.templateID = patriotTpl->getTemplateID();
        ghostPat.ownerPlayerIndex = owner->getPlayerIndex(); ghostPat.isGhost = true;
        ghostPat.modelCondLo = 1ull << MODELCONDITION_DAMAGED;
        NetObjectState ownPat = t1; ownPat.objectID = 11306; ownPat.templateID = patriotTpl->getTemplateID();
        ownPat.posX = quantizePosXY(1050);

        applyObjects({t1, t2, scorp, ovl, gat, ghostPat, ownPat}, 860, viewer);

        // Shared tunnel inventory: both t1 and t2 must show scorp.
        std::vector<uint32_t> p1, p2;
        if (passengers(t1.objectID, [](Object* p, void* out){ static_cast<std::vector<uint32_t>*>(out)->push_back(p->getID()); }, &p1) != 1 || p1[0] != scorp.objectID)
            return failAt("tunnel_t1");
        if (passengers(t2.objectID, [](Object* p, void* out){ static_cast<std::vector<uint32_t>*>(out)->push_back(p->getID()); }, &p2) != 1 || p2[0] != scorp.objectID)
            return failAt("tunnel_t2");

        // Portable structure upgrade (Overlord Gatling Cannon) must NOT appear as an ejectable passenger.
        if (passengers(ovl.objectID) != 0) return failAt("portable_excluded");

        // Ghost created directly as ghost must still receive its ModelConditionFlags.
        Object* ghostObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(ghostPat.objectID));
        if (!ghostObj || !ghostObj->getDrawable() || !ghostObj->getDrawable()->getModelConditionFlags().test(MODELCONDITION_DAMAGED))
            return failAt("ghost_modelcond");

        // Energy::setSnapshotTotals must reconcile brownout state on owned KINDOF_POWERED proxies.
        Object* ownPatObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(ownPat.objectID));
        if (!ownPatObj || !localMut->getEnergy()) return failAt("patriot_spawn");
        localMut->getEnergy()->setSnapshotTotals(10, 0);
        if (!localMut->getEnergy()->hasSufficientPower() || ownPatObj->isDisabledByType(DISABLED_UNDERPOWERED))
            return failAt("brownout_init");
        localMut->getEnergy()->setSnapshotTotals(0, 5);
        if (localMut->getEnergy()->hasSufficientPower() || !ownPatObj->isDisabledByType(DISABLED_UNDERPOWERED))
            return failAt("brownout_on");
        localMut->getEnergy()->setSnapshotTotals(10, 5);
        if (!localMut->getEnergy()->hasSufficientPower() || ownPatObj->isDisabledByType(DISABLED_UNDERPOWERED))
            return failAt("brownout_off");

        // TheSuperHackers @feature CTO2 2026-12-13 Exercise real player-grid application in isolated proxy QA.
        char gridFixture[2]={};
        if (GetEnvironmentVariableA("ZH_TEST_GRID_FIXTURE",gridFixture,2)==1 && gridFixture[0]=='1') {
            Player* ally=ThePlayerList->getPlayerFromSlotIndex(2);
            if (!ally || local->getRelationship(ally->getDefaultTeam())!=ALLIES ||
                local->getRelationship(owner->getDefaultTeam())==ALLIES) return failAt("grid_teams");
            NetObjectState allied=ownPat, enemy=ownPat;
            allied.ownerPlayerIndex=ally->getPlayerIndex(); allied.objectID=11307; allied.posX=quantizePosXY(1250);
            enemy.ownerPlayerIndex=owner->getPlayerIndex(); enemy.objectID=11308; enemy.posX=quantizePosXY(1450);
            NetPlayerState ps{};
            ps.grids.resize(ThePlayerList->getPlayerCount());
            const int indexes[]={viewer,ally->getPlayerIndex(),owner->getPlayerIndex()};
            for (int idx:indexes) ps.grids[idx]={10,5,0};
            ps.grids[indexes[1]]={0,5,0};
            applyGridSnapshots(ps);
            applyObjects({ownPat,allied,enemy},861,viewer);
            const auto maskMatches=[&](unsigned expected) {
                for (int i=0;i<3;++i) {
                    Object* proxy=TheGameLogic->findObjectByID(static_cast<ObjectID>(11306+i));
                    const auto* player=ThePlayerList->getNthPlayer(indexes[i]);
                    const bool down=(expected & (1u<<i))!=0;
                    if (!proxy || proxy->getControllingPlayer()!=player || !proxy->getDrawable() ||
                        bool(player->getEnergy()->hasSufficientPower())==down ||
                        bool(proxy->isDisabledByType(DISABLED_UNDERPOWERED))!=down ||
                        bool(proxy->getDrawable()->getShouldAnimate(TRUE))==down) return false;
                }
                return true;
            };
            if (!maskMatches(2)) return failAt("grid_spawn_in_outage");
            for (unsigned mask:{0u,1u,2u,4u,7u,5u,0u}) {
                for (int i=0;i<3;++i) ps.grids[indexes[i]].produced=(mask&(1u<<i)) ? 0u : 10u;
                applyGridSnapshots(ps);
                applyGridSnapshots(ps);
                if (!maskMatches(mask)) return failAt("grid_recovery");
            }
            ps.grids[indexes[1]]={0,0,TheGameLogic->getFrame()+60};
            applyGridSnapshots(ps);
            if (!maskMatches(2)) return failAt("grid_timed_outage");
            ps.grids[indexes[1]]={10,5,0};
            applyGridSnapshots(ps);
            if (!maskMatches(0)) return failAt("grid_timer_cleared");
            printf("[ProxyTest] grid recovery PASS\n");
        }

        // Side-effect-free player upgrade presentation mirror (add, in-progress, and clear).
        if (TheUpgradeCenter)
        {
            if (const UpgradeTemplate* ut = TheUpgradeCenter->findUpgrade("Upgrade_ChinaRadar"))
            {
                UpgradeMaskType empty, comp, inprog;
                empty.clear(); comp = ut->getUpgradeMask(); inprog = ut->getUpgradeMask();
                if (!localMut->setPresentationUpgrades(empty, inprog)) return failAt("upg_inprog_set");
                if (!localMut->hasUpgradeInProduction(ut) || localMut->hasUpgradeComplete(ut)) return failAt("upg_inprog_check");
                if (!localMut->setPresentationUpgrades(comp, empty)) return failAt("upg_comp_set");
                if (!localMut->hasUpgradeComplete(ut) || localMut->hasUpgradeInProduction(ut)) return failAt("upg_comp_check");
                if (!localMut->setPresentationUpgrades(empty, empty)) return failAt("upg_clear");
                if (localMut->hasUpgradeComplete(ut) || localMut->hasUpgradeInProduction(ut)) return failAt("upg_cleared_check");
            }
        }

        // General Promotion mirror (XP progress, rank thresholds, max rank) and server-side OWNER EVA_GeneralLevelUp.
        {
            if (!TheRankInfoStore || !TheScienceStore || TheRankInfoStore->getRankLevelCount() < 5)
                return failAt("promo_stores");
            const RankInfo* r1 = TheRankInfoStore->getRankInfo(1);
            const RankInfo* r2 = TheRankInfoStore->getRankInfo(2);
            const RankInfo* r3 = TheRankInfoStore->getRankInfo(3);
            const RankInfo* r5 = TheRankInfoStore->getRankInfo(5);
            if (!r1 || !r2 || !r3 || !r5 || r2->m_skillPointsNeeded <= 0 || r3->m_skillPointsNeeded <= r2->m_skillPointsNeeded)
                return failAt("promo_ranks");

            Int rank = 1, skill = 0, points = 1;
            ScienceVec known;
            NetPlayerState ps{};
            ps.rankLevel = 1;
            ps.skillPoints = static_cast<uint32_t>(r2->m_skillPointsNeeded / 2);
            ps.sciencePurchasePoints = 1;
            const ScienceType rank1Sci = !r1->m_sciencesGranted.empty() ? r1->m_sciencesGranted[0] : SCIENCE_INVALID;
            const ScienceType rank3Sci = !r3->m_sciencesGranted.empty() ? r3->m_sciencesGranted[0] : SCIENCE_INVALID;
            if (!TheScienceStore->isValidScience(rank1Sci) || !TheScienceStore->isValidScience(rank3Sci))
                return failAt("promo_sci");
            ps.sciences = { static_cast<uint32_t>(rank1Sci) };
            if (!mirrorProgression(ps, rank, skill, points, known) || rank != 1 || skill != r2->m_skillPointsNeeded / 2 || points != 1)
                return failAt("promo_mid_r1");
            if (mirrorProgression(ps, rank, skill, points, known))
                return failAt("promo_idempotent");

            // Rank 2 mid-level XP progress bar check.
            const Int r2Mid = r2->m_skillPointsNeeded + (r3->m_skillPointsNeeded - r2->m_skillPointsNeeded) / 2;
            ps.rankLevel = 2;
            ps.skillPoints = static_cast<uint32_t>(r2Mid);
            ps.sciencePurchasePoints = 2;
            if (!mirrorProgression(ps, rank, skill, points, known) || rank != 2 || skill != r2Mid || points != 2)
                return failAt("promo_r2");
            const Int r2Pct = ((skill - r2->m_skillPointsNeeded) * 100) / (r3->m_skillPointsNeeded - r2->m_skillPointsNeeded);
            if (r2Pct < 45 || r2Pct > 55)
                return failAt("promo_r2_pct");

            // Rank 5 max rank + invalid XP rejection.
            ps.rankLevel = 5;
            ps.skillPoints = static_cast<uint32_t>(r5->m_skillPointsNeeded);
            ps.sciencePurchasePoints = 3;
            ps.sciences = { static_cast<uint32_t>(rank1Sci), static_cast<uint32_t>(rank3Sci) };
            if (!mirrorProgression(ps, rank, skill, points, known) || rank != 5 || skill != r5->m_skillPointsNeeded || points != 3)
                return failAt("promo_r5");
            NetPlayerState badXp = ps;
            badXp.skillPoints = 0x80000000u;
            if (mirrorProgression(badXp, rank, skill, points, known) || skill != r5->m_skillPointsNeeded)
                return failAt("promo_bad_xp");

            // Server-side promotion on non-local player (slot 1) must emit EVA_GeneralLevelUp with OWNER audience.
            owner->resetRank();
            NetEventBus::reset();
            NetEventBus::setEnabled(true);
            const Bool gained = owner->addSkillPoints(r2->m_skillPointsNeeded);
            std::vector<CapturedNetEvent> evs;
            NetEventBus::drainEvents(evs);
            bool sawOwnerPromoEva = false;
            for (const auto& cap : evs)
            {
                if (cap.ev.kind == NetEventKind::EVA &&
                    cap.ev.audience == NetEventAudience::OWNER &&
                    static_cast<int>(cap.ev.player) == owner->getPlayerIndex() &&
                    NetEventBus::getStringTable().lookup(cap.ev.nameId) == "GENERALLEVELUP")
                {
                    sawOwnerPromoEva = true;
                }
            }
            NetEventBus::setEnabled(false);
            NetEventBus::reset();
            owner->resetRank();
            if (!gained || !sawOwnerPromoEva)
                return failAt("promo_owner_eva");
            printf("[ProxyTest] general promotions PASS\n");
        }

        // objectID == 0 must be ignored cleanly by createProxy.
        NetObjectState badZero = t1; badZero.objectID = 0;
        if (createProxy(badZero) != nullptr) return failAt("zero_id");

        applyObjects({}, 862, viewer);
        TheGameLogic->processDestroyList();
        if (!m_proxies.empty() || TheGameLogic->getObjectCount() != baseline) return failAt("audit_teardown");
        printf("[ProxyTest] audit fixes PASS\n");
    }

    // Protocol v13 regressions: dynamic shroudClearingRange (Spy Drone), spied enemy vision (CIA Intelligence),
    // building construction completion shroud clear, Particle Cannon overridableActive, MSG_DO_WEAPON_AT_LOCATION 3/4 args,
    // and Rally Point displayRally + RallyPointMarker ControlBar drawable lifecycle.
    {
        const auto* droneTpl = TheThingFactory->findTemplate("AmericaVehicleSpyDrone", FALSE);
        const auto* barracksTpl = TheThingFactory->findTemplate("AmericaBarracks", FALSE);
        const auto* cannonTpl = TheThingFactory->findTemplate("AmericaParticleCannonUplink", FALSE);
        const auto* enemyTankTpl = TheThingFactory->findTemplate("AmericaTankCrusader", FALSE);
        if (!droneTpl || !barracksTpl || !cannonTpl || !enemyTankTpl) return failAt("v13_templates");

        // 1. MSG_DO_WEAPON_AT_LOCATION accepts both 3 args and 4 args (objectInWay), rejects 2 or 5 args.
        {
            UserCmd w3{};
            w3.msgType = static_cast<uint16_t>(GameMessage::MSG_DO_WEAPON_AT_LOCATION);
            w3.args = { UserCmdArg::makeInt(0), UserCmdArg::makeLocation(1000.f, 600.f, 40.f), UserCmdArg::makeInt(1) };
            if (!validator.validate(viewer, w3, 5.0).accepted) return failAt("weapon_loc_3");

            UserCmd w4 = w3;
            w4.args.push_back(UserCmdArg::makeObjectID(static_cast<uint32_t>(INVALID_ID)));
            if (!validator.validate(viewer, w4, 5.1).accepted) return failAt("weapon_loc_4_invalid");

            UserCmd w2{};
            w2.msgType = w3.msgType;
            w2.args = { UserCmdArg::makeInt(0), UserCmdArg::makeLocation(1000.f, 600.f, 40.f) };
            if (validator.validate(viewer, w2, 5.2).reasonCode != RejectReason::InvalidArgs) return failAt("weapon_loc_2");
        }

        // 2. Dynamic shroudClearingRange (Spy Drone starts at 0, grows to 250 -> clears client shroud).
        Coord3D spyPos{ 1800.f, 1800.f, 40.f };
        NetObjectState drone{};
        drone.objectID = 11400; drone.templateID = droneTpl->getTemplateID();
        drone.ownerPlayerIndex = static_cast<uint8_t>(viewer);
        drone.posX = quantizePosXY(spyPos.x); drone.posY = quantizePosXY(spyPos.y); drone.posZ = quantizePosZ(spyPos.z);
        drone.maxHealth = drone.health = quantizeHealth(100); drone.constructionPercent = CONSTRUCTION_MAX;
        drone.shroudClearingRange = 0;

        NetObjectState enemyTank = drone;
        enemyTank.objectID = 11401; enemyTank.templateID = enemyTankTpl->getTemplateID();
        enemyTank.ownerPlayerIndex = owner->getPlayerIndex();
        enemyTank.posX = quantizePosXY(2200.f); enemyTank.posY = quantizePosXY(1800.f);
        enemyTank.shroudClearingRange = 0; enemyTank.visionSpied = false;
        Coord3D enemyPos{ 2200.f, 1800.f, 40.f };

        NetObjectState cannon = drone;
        cannon.objectID = 11402; cannon.templateID = cannonTpl->getTemplateID();
        cannon.posX = quantizePosXY(900.f); cannon.posY = quantizePosXY(700.f);
        cannon.shroudClearingRange = 200; cannon.overridableActive = false;

        NetObjectState barracks = drone;
        barracks.objectID = 11403; barracks.templateID = barracksTpl->getTemplateID();
        barracks.posX = quantizePosXY(1100.f); barracks.posY = quantizePosXY(700.f);
        barracks.shroudClearingRange = 200;
        barracks.statusBits = 1ull << OBJECT_STATUS_UNDER_CONSTRUCTION;
        barracks.constructionPercent = 50;

        applyObjects({drone, enemyTank, cannon, barracks}, 870, viewer);
        Object* droneObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(drone.objectID));
        Object* enemyObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(enemyTank.objectID));
        Object* cannonObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(cannon.objectID));
        Object* barracksObj = TheGameLogic->findObjectByID(static_cast<ObjectID>(barracks.objectID));
        if (!droneObj || !enemyObj || !cannonObj || !barracksObj) return failAt("v13_spawn");

        if (droneObj->getShroudClearingRange() != 0.0f) return failAt("drone_init_range");
        if (ThePartitionManager && ThePartitionManager->getShroudStatusForPlayer(viewer, &spyPos) == CELLSHROUD_CLEAR)
            return failAt("drone_initially_clear");
        if (cannonObj->findSpecialPowerWithOverridableDestinationActive() != nullptr) return failAt("cannon_init_override");

        // Spy Drone ramps up to 250, enemyTank becomes visionSpied (CIA Intelligence), cannon fires (overridableActive=true), barracks finishes + sets rally point.
        drone.shroudClearingRange = 250;
        enemyTank.shroudClearingRange = 250;
        enemyTank.visionSpied = true;
        cannon.overridableActive = true;
        barracks.statusBits = 0;
        barracks.constructionPercent = CONSTRUCTION_MAX;
        barracks.rally = { true, quantizePosXY(1260.f), quantizePosXY(760.f), quantizePosZ(40.f) };

        if (TheInGameUI && barracksObj->getDrawable())
            TheInGameUI->selectDrawable(barracksObj->getDrawable());

        applyObjects({drone, enemyTank, cannon, barracks}, 872, viewer);

        if (std::fabs(droneObj->getShroudClearingRange() - 250.0f) > 0.5f) return failAt("drone_range_250");
        if (ThePartitionManager && ThePartitionManager->getShroudStatusForPlayer(viewer, &spyPos) != CELLSHROUD_CLEAR)
            return failAt("drone_shroud_clear");
        if ((enemyObj->getVisionSpiedMask() & (1u << viewer)) == 0) return failAt("enemy_spied_mask");
        if (ThePartitionManager && ThePartitionManager->getShroudStatusForPlayer(viewer, &enemyPos) != CELLSHROUD_CLEAR)
            return failAt("enemy_spied_clear");
        if (cannonObj->findSpecialPowerWithOverridableDestinationActive() == nullptr) return failAt("cannon_active_override");

        // Check Rally Point displayRally + ControlBar RallyPointMarker creation (when GUI is initialized).
        const ExitInterface* bExit = barracksObj->getObjectExitInterface();
        const Coord3D* dispRally = bExit ? bExit->displayRally() : nullptr;
        if (!dispRally || std::fabs(dispRally->x - 1260.f) > 0.5f || std::fabs(dispRally->y - 760.f) > 0.5f)
            return failAt("barracks_display_rally");
        if (TheControlBar && TheGameClient && !TheGlobalData->m_headless)
        {
            TheControlBar->update();
            bool foundMarker = false;
            for (Drawable* d = TheGameClient->firstDrawable(); d; d = d->getNextDrawable())
            {
                if (d->getTemplate() && d->getTemplate()->getName() == "RallyPointMarker")
                {
                    const Coord3D* mp = d->getPosition();
                    if (mp && std::fabs(mp->x - 1260.f) < 1.f && std::fabs(mp->y - 760.f) < 1.f)
                        foundMarker = true;
                }
            }
            if (!foundMarker) return failAt("rally_marker_drawable");
        }

        // Expire visionSpied + overridableActive and verify clean teardown.
        enemyTank.visionSpied = false;
        enemyTank.shroudClearingRange = 0;
        cannon.overridableActive = false;
        applyObjects({drone, enemyTank, cannon, barracks}, 874, viewer);
        if ((enemyObj->getVisionSpiedMask() & (1u << viewer)) != 0) return failAt("enemy_spied_cleared");
        if (cannonObj->findSpecialPowerWithOverridableDestinationActive() != nullptr) return failAt("cannon_cleared_override");

        if (TheInGameUI) TheInGameUI->deselectAllDrawables();
        applyObjects({}, 876, viewer);
        TheGameLogic->processDestroyList();
        if (!m_proxies.empty() || TheGameLogic->getObjectCount() != baseline) return failAt("v13_teardown");
        printf("[ProxyTest] v13 vision, abilities & rally PASS\n");
    }
    return true;
}
