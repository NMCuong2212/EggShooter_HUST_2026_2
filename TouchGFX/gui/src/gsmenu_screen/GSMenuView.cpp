#include <gui/gsmenu_screen/GSMenuView.hpp>

#include <texts/TextKeysAndLanguages.hpp>
#include <touchgfx/Color.hpp>

GSMenuView::GSMenuView()
    : isPopupVisible(false),
      buttonCallback(this, &GSMenuView::buttonCallbackHandler)
{

}

void GSMenuView::setupScreen()
{
    GSMenuViewBase::setupScreen();

    // 1. Configure the popup background
    popupBackground.setPosition(0, 0, 240, 320);
    popupBackground.setColor(touchgfx::Color::getColorFromRGB(0, 0, 0));
    popupBackground.setAlpha(180); // Semi-transparent overlay
    popupBackground.setVisible(false);
    add(popupBackground);

    // 2. Configure the high score text widget
    highscoreText.setTypedText(touchgfx::TypedText(T_HIGHSCORETEXT));
    highscoreText.setColor(touchgfx::Color::getColorFromRGB(255, 255, 255));
    highscoreText.setPosition(10, 140, 220, 40);
    highscoreText.setWildcard(highscoreBuffer);
    highscoreText.setVisible(false);
    add(highscoreText);

    // 3. Set custom action handlers for btn_highScore and btn_back
    btn_highScore.setAction(buttonCallback);
    btn_back.setAction(buttonCallback);
}

void GSMenuView::tearDownScreen()
{
    GSMenuViewBase::tearDownScreen();
}

void GSMenuView::buttonCallbackHandler(const touchgfx::AbstractButtonContainer& src)
{
    if (&src == &btn_highScore)
    {
        int score = presenter->getHighScore();
        touchgfx::Unicode::snprintf(highscoreBuffer, 16, "%d", score);
        showHighscorePopup(true);
    }
    else if (&src == &btn_back)
    {
        if (isPopupVisible)
        {
            showHighscorePopup(false);
        }
        else
        {
            // Go to IntroScreen (default behavior of btn_back)
            application().gotoIntroScreenScreenBlockTransition();
        }
    }
}

void GSMenuView::showHighscorePopup(bool visible)
{
    isPopupVisible = visible;
    popupBackground.setVisible(visible);
    highscoreText.setVisible(visible);

    popupBackground.invalidate();
    highscoreText.invalidate();
}

void GSMenuView::handleClickEvent(const touchgfx::ClickEvent& event)
{
    if (isPopupVisible && event.getType() == touchgfx::ClickEvent::PRESSED)
    {
        showHighscorePopup(false);
    }
    else
    {
        GSMenuViewBase::handleClickEvent(event);
    }
}
