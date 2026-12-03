#include <gui/model/Model.hpp>
#include <gui/model/ModelListener.hpp>

#ifndef SIMULATOR
extern "C"
{
#include "main.h"
}
#endif

Model::Model()
    : modelListener(0),
      headlightMode(HEADLIGHT_AUTO),
      turnSignal(TURN_NONE),
      headlightOn(false),
      blinkOn(true),
      overspeedWarning(false),
      speedKmh(65),
      rpmPercent(36),
      ambientRaw(3700),
      potRaw(1500)
{
#ifdef SIMULATOR
    blinkCounter = 0;
#else
    pendingCommandHead = 0;
    pendingCommandCount = 0;
#endif
}

void Model::tick()
{
#ifndef SIMULATOR
    retryPendingCommands();

    AppState state;
    if (App_ReadState(&state))
    {
        ambientRaw    = state.ambientRaw;
        potRaw        = state.potRaw;
        speedKmh      = state.speedKmh;
        rpmPercent    = state.rpmPercent;
        headlightMode = static_cast<HeadlightMode>(state.headlightMode);
        headlightOn   = state.headlightOn != 0;
        turnSignal    = static_cast<TurnSignal>(state.turnSignal);
        blinkOn       = state.blinkOn != 0;
        overspeedWarning = state.overspeedWarning != 0;
    }
#else

    // 보드의 WarningTask와 같은 히스테리시스(130 km/h에 켜지고 120 km/h에 꺼짐)
    if (!overspeedWarning && speedKmh >= APP_OVERSPEED_ON)
    {
        overspeedWarning = true;
    }
    else if (overspeedWarning && speedKmh <= APP_OVERSPEED_OFF)
    {
        overspeedWarning = false;
    }

    if (headlightMode == HEADLIGHT_AUTO &&
        !headlightOn && ambientRaw < APP_LIGHT_ON_THRESHOLD)
    {
        headlightOn = true;
    }
    else if (headlightMode == HEADLIGHT_AUTO &&
             headlightOn && ambientRaw > APP_LIGHT_OFF_THRESHOLD)
    {
        headlightOn = false;
    }
    else if (headlightMode != HEADLIGHT_AUTO)
    {
        headlightOn = headlightMode == HEADLIGHT_ON;
    }

    if (turnSignal == TURN_NONE)
    {
        blinkCounter = 0;
        blinkOn = true;
    }
    else if (++blinkCounter >= BLINK_TICKS)
    {
        blinkCounter = 0;
        blinkOn = !blinkOn;
    }

#endif
}

bool Model::isHeadlightOn() const
{
    return headlightOn;
}

void Model::cycleHeadlightMode()
{
#ifndef SIMULATOR
    postCommand(APP_CMD_HEADLIGHT_CYCLE);
#else
    headlightMode = static_cast<HeadlightMode>((headlightMode + 1) % HEADLIGHT_MODE_COUNT);
#endif
}

void Model::toggleTurnSignal(TurnSignal which)
{
#ifndef SIMULATOR
    postCommand(which == TURN_LEFT ? APP_CMD_TURN_LEFT : APP_CMD_TURN_RIGHT);
#else
    turnSignal = (turnSignal == which) ? TURN_NONE : which;

    blinkCounter = 0;
    blinkOn = true;
#endif
}

void Model::toggleHazard()
{
#ifndef SIMULATOR
    postCommand(APP_CMD_HAZARD_TOGGLE);
#else
    turnSignal = (turnSignal == TURN_HAZARD) ? TURN_NONE : TURN_HAZARD;

    blinkCounter = 0;
    blinkOn = true;
#endif
}

#ifndef SIMULATOR
void Model::postCommand(uint8_t command)
{
    if (pendingCommandCount == 0U &&
        App_PostCommand(static_cast<AppCommand>(command)))
    {
        return;
    }

    if (pendingCommandCount < PENDING_COMMAND_CAPACITY)
    {
        const uint8_t tail = static_cast<uint8_t>(
            (pendingCommandHead + pendingCommandCount) % PENDING_COMMAND_CAPACITY);
        pendingCommands[tail] = command;
        ++pendingCommandCount;
    }
    else
    {
        App_ReportDroppedCommand(static_cast<AppCommand>(command));
    }
}

void Model::retryPendingCommands()
{
    while (pendingCommandCount > 0U)
    {
        const AppCommand command =
            static_cast<AppCommand>(pendingCommands[pendingCommandHead]);

        if (!App_PostCommand(command))
        {
            break;
        }

        pendingCommandHead = static_cast<uint8_t>(
            (pendingCommandHead + 1U) % PENDING_COMMAND_CAPACITY);
        --pendingCommandCount;
    }
}
#endif
