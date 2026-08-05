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
      speedKmh(65),
      rpmPercent(36),
      ambientRaw(3700),
      potRaw(1500)
{
#ifdef SIMULATOR
    blinkCounter = 0;
#endif
}

void Model::tick()
{
#ifndef SIMULATOR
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
    }
#else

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
    App_PostCommand(APP_CMD_HEADLIGHT_CYCLE);
#else
    headlightMode = static_cast<HeadlightMode>((headlightMode + 1) % HEADLIGHT_MODE_COUNT);
#endif
}

void Model::toggleTurnSignal(TurnSignal which)
{
#ifndef SIMULATOR
    App_PostCommand(which == TURN_LEFT ? APP_CMD_TURN_LEFT : APP_CMD_TURN_RIGHT);
#else
    turnSignal = (turnSignal == which) ? TURN_NONE : which;

    blinkCounter = 0;
    blinkOn = true;
#endif
}
