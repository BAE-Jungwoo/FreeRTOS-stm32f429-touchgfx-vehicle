#include <gui/common/FrontendApplication.hpp>
#include <gui/common/FrontendHeap.hpp>
#include <touchgfx/transitions/NoTransition.hpp>
#include <gui/info_screen/InfoView.hpp>
#include <gui/info_screen/InfoPresenter.hpp>

FrontendApplication::FrontendApplication(Model& m, FrontendHeap& heap)
    : FrontendApplicationBase(m, heap),
      infoTransitionCallback()
{
}

void FrontendApplication::gotoInfoScreen()
{
    // 전환은 그리기가 끝난 뒤에 일어나야 하므로 콜백으로 예약한다.
    infoTransitionCallback = touchgfx::Callback<FrontendApplication>(this, &FrontendApplication::gotoInfoScreenImpl);
    pendingScreenTransitionCallback = &infoTransitionCallback;
}

void FrontendApplication::gotoInfoScreenImpl()
{
    touchgfx::makeTransition<InfoView, InfoPresenter, touchgfx::NoTransition, Model>(
        &currentScreen, &currentPresenter, frontendHeap, &currentTransition, &model);
}
