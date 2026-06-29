#ifndef GSMENUVIEW_HPP
#define GSMENUVIEW_HPP

#include <gui_generated/gsmenu_screen/GSMenuViewBase.hpp>
#include <gui/gsmenu_screen/GSMenuPresenter.hpp>

#include <touchgfx/widgets/Box.hpp>
#include <touchgfx/widgets/TextAreaWithWildcard.hpp>

class GSMenuView : public GSMenuViewBase
{
public:
    GSMenuView();
    virtual ~GSMenuView() {}
    virtual void setupScreen();
    virtual void tearDownScreen();
    virtual void handleClickEvent(const touchgfx::ClickEvent& event);

protected:
    touchgfx::Box popupBackground;
    touchgfx::TextAreaWithOneWildcard highscoreText;
    touchgfx::Unicode::UnicodeChar highscoreBuffer[16];
    bool isPopupVisible;

    touchgfx::Callback<GSMenuView, const touchgfx::AbstractButtonContainer&> buttonCallback;
    void buttonCallbackHandler(const touchgfx::AbstractButtonContainer& src);

    void showHighscorePopup(bool visible);
};

#endif // GSMENUVIEW_HPP
