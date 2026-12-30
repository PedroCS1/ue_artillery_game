#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/World.h"
#include "MainMenuWidget.h"
#include "MenuPlayerController.h"
#include "MenuStyle.h"
#include "Tests/AutomationCommon.h"

namespace
{
	/** Exercise the actual Designer buttons, including the selected state, without opening external links. */
	class FCheckMenuNavigation : public IAutomationLatentCommand
	{
	public:
		explicit FCheckMenuNavigation(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			const auto* Controller = World ? Cast<AMenuPlayerController>(World->GetFirstPlayerController()) : nullptr;
			UMainMenuWidget* Menu = Controller ? Cast<UMainMenuWidget>(Controller->GetScreen()) : nullptr;
			if (!Menu)
			{
				if (FPlatformTime::Seconds() < Deadline)
				{
					return false;
				}
				Test.AddError(TEXT("The main menu was never created"));
				return true;
			}

			auto* Pages = Cast<UWidgetSwitcher>(Menu->GetWidgetFromName(TEXT("Pages")));
			if (!Test.TestNotNull(TEXT("Main menu page switcher"), Pages))
			{
				return true;
			}
			auto Click = [&](FName Name, UMainMenuWidget::EPage Expected)
			{
				auto* Entry = Cast<UMenuButton>(Menu->GetWidgetFromName(Name));
				auto* States = Entry ? Cast<UWidgetSwitcher>(Entry->GetWidgetFromName(TEXT("States"))) : nullptr;
				auto* Button = States ? Cast<UButton>(States->GetActiveWidget()) : nullptr;
				if (Test.TestNotNull(Name.ToString(), Button))
				{
					Button->OnClicked.Broadcast();
					Test.TestEqual(Name.ToString(), Pages->GetActiveWidgetIndex(), static_cast<int32>(Expected));
				}
			};
			Click(TEXT("PlayButton"), UMainMenuWidget::EPage::Play);
			Click(TEXT("PlayBackButton"), UMainMenuWidget::EPage::Title);
			Click(TEXT("CreditsButton"), UMainMenuWidget::EPage::Credits);
			Click(TEXT("CreditsBackButton"), UMainMenuWidget::EPage::Title);
			return true;
		}

	private:
		FAutomationTestBase& Test;
		const double Deadline = FPlatformTime::Seconds() + 30.0;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWidgetNavigationTest, "Artillery.UI.Navigation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FWidgetNavigationTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_MainMenu"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FCheckMenuNavigation(*this));
	return true;
}

#endif
