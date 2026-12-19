#pragma once
// TheSuperHackers @feature CTO2 2026-12-13 Shared control-bar emission and headless regression entry.
#include "Common/MessageStream.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/Module/ProductionUpdate.h"
namespace Net {
inline ProductionID emitProductionInput(ProductionUpdateInterface* producer,const ThingTemplate* unit)
{
    const ProductionID id=producer->requestUniqueUnitID();
    auto* msg=TheMessageStream->appendMessage(GameMessage::MSG_QUEUE_UNIT_CREATE);
    msg->appendIntegerArgument(unit->getTemplateID());
    msg->appendIntegerArgument(id);
    return id;
}
}
