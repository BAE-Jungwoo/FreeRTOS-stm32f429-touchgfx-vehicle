#ifndef MODEL_HPP
#define MODEL_HPP

#include <touchgfx/Utils.hpp>
#include <gui/common/AppConfig.h>
#include <stdint.h>

class ModelListener;

/** RTOS의 차량 상태를 TouchGFX에 전달하는 모델. */
class Model
{
public:
    /** 헤드라이트 동작 모드. AUTO 일 때만 조도 센서가 판단한다. */
    enum HeadlightMode
    {
        HEADLIGHT_AUTO = 0,
        HEADLIGHT_ON,
        HEADLIGHT_OFF,
        HEADLIGHT_MODE_COUNT
    };

    /** 방향지시등. HAZARD에서는 좌우가 동시에 점멸한다. */
    enum TurnSignal
    {
        TURN_NONE = 0,
        TURN_LEFT,
        TURN_RIGHT,
        TURN_HAZARD
    };

    Model();

    void bind(ModelListener* listener)
    {
        modelListener = listener;
    }

    /** 매 프레임 최신 제어 상태를 논블로킹으로 읽는다. */
    void tick();

    // ── 헤드라이트 ────────────────────────────────────────────
    /** AUTO -> ON -> OFF -> AUTO 순으로 순환 */
    void cycleHeadlightMode();
    HeadlightMode getHeadlightMode() const
    {
        return headlightMode;
    }
    /** ControlTask가 계산한 실제 점등 여부 */
    bool isHeadlightOn() const;

    // ── 방향지시등 ────────────────────────────────────────────
    /** 켜져 있는 쪽을 다시 누르면 꺼진다. */
    void toggleTurnSignal(TurnSignal which);
    /** 비상등을 켜거나 끈다. */
    void toggleHazard();
    TurnSignal getTurnSignal() const
    {
        return turnSignal;
    }

    /** ControlTask가 계산한 방향지시등 점등 위상. */
    bool getBlinkPhase() const
    {
        return blinkOn;
    }

    /** 시뮬레이터용 깜빡임 반주기. */
    static const int BLINK_TICKS = APP_SIM_BLINK_TICKS;

    // ── 센서에서 유도한 값 ────────────────────────────────────
    int getSpeed() const
    {
        return speedKmh;
    }
    /** WarningTask가 판단한 과속 경고 상태. */
    bool isOverspeedWarning() const
    {
        return overspeedWarning;
    }
    int getRpmPercent() const
    {
        return rpmPercent;
    }
    int getAmbientRaw() const
    {
        return ambientRaw;
    }
    int getPotRaw() const
    {
        return potRaw;
    }

    /** 게이지의 최대 속도. */
    static const int MAX_SPEED = APP_MAX_SPEED_KMH;

protected:
    ModelListener* modelListener;

    HeadlightMode headlightMode;
    TurnSignal turnSignal;
    bool headlightOn;
    bool blinkOn;
    bool overspeedWarning;

#ifdef SIMULATOR
    int blinkCounter;
#else
    enum { PENDING_COMMAND_CAPACITY = 8 };

    void postCommand(uint8_t command);
    void retryPendingCommands();

    uint8_t pendingCommands[PENDING_COMMAND_CAPACITY];
    uint8_t pendingCommandHead;
    uint8_t pendingCommandCount;
#endif

    int speedKmh;
    int rpmPercent;
    int ambientRaw;
    int potRaw;
};

#endif /* MODEL_HPP */
