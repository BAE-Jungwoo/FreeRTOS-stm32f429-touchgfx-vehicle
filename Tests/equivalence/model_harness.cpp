/*
 * GUI 모델(Model.cpp) 비교 시험용 가짜 환경.
 * ControlTask 쪽 함수(App_PostCommand 등)를 가짜로 두고, 터치 명령 보류 버퍼가
 * 차고 비는 과정을 시드별 무작위 입력으로 실행해 기록한다.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <gui/model/Model.hpp>

extern "C"
{
#include "main.h"
}

static unsigned long long rng;
static unsigned long step;
static bool controlBusy;

static unsigned Rand(unsigned n)
{
    rng = rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<unsigned>(rng >> 33) % n;
}

extern "C" uint8_t App_PostCommand(AppCommand command)
{
    const uint8_t ok = controlBusy ? 0U : 1U;
    std::printf("%6lu POST cmd=%u ok=%u\n", step, static_cast<unsigned>(command), ok);
    return ok;
}

extern "C" uint8_t App_ReadState(AppState* state)
{
    (void)state;
    return 0U;
}

extern "C" void App_ReportDroppedCommand(AppCommand command)
{
    std::printf("%6lu DROP cmd=%u\n", step, static_cast<unsigned>(command));
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        return 2;
    }
    rng = std::strtoull(argv[1], NULL, 10) * 2654435761ULL + 7ULL;

    Model model;
    for (step = 0; step < 20000; step++)
    {
        /* 제어 태스크 명령 큐가 가득 찬 구간을 길게 만들어 보류 버퍼(8칸)가 넘치게 한다. */
        if (Rand(100) < 3)
        {
            controlBusy = !controlBusy;
        }

        const unsigned r = Rand(100);
        if (r < 40)
        {
            std::printf("%6lu TICK\n", step);
        }
        else
        {
            /* 이 조작이 보내야 하는 명령 값. 검사 쪽이 POST/DROP의 cmd와 맞춰 본다. */
            const unsigned expected = (r < 55) ? APP_CMD_HEADLIGHT_CYCLE
                                    : (r < 70) ? APP_CMD_TURN_LEFT
                                    : (r < 85) ? APP_CMD_TURN_RIGHT
                                    :            APP_CMD_HAZARD_TOGGLE;
            std::printf("%6lu CALL cmd=%u\n", step, expected);
        }
        if (r < 40)
        {
            model.tick();
        }
        else if (r < 55)
        {
            model.cycleHeadlightMode();
        }
        else if (r < 70)
        {
            model.toggleTurnSignal(Model::TURN_LEFT);
        }
        else if (r < 85)
        {
            model.toggleTurnSignal(Model::TURN_RIGHT);
        }
        else
        {
            model.toggleHazard();
        }
    }
    std::printf("END\n");
    return 0;
}
