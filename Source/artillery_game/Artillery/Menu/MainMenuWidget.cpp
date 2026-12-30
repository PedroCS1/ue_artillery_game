#include "MainMenuWidget.h"

#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MenuStyle.h"
#include "RoomSubsystem.h"

namespace
{
	const TCHAR* LinkedInURL = TEXT("https://www.linkedin.com/in/pedro-cavalcanti-de-sousa-aa274091");
	const TCHAR* ItchURL = TEXT("https://pedrocs.itch.io/");

	void OpenLink(const TCHAR* URL)
	{
		FPlatformProcess::LaunchURL(URL, nullptr, nullptr);
	}
}

void UMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	URoomSubsystem* Room = GetGameInstance()->GetSubsystem<URoomSubsystem>();
	PlayButton->OnPressedNative.AddUObject(this, &ThisClass::ShowPage, EPage::Play);
	CreditsButton->OnPressedNative.AddUObject(this, &ThisClass::ShowPage, EPage::Credits);
	ExitButton->OnPressedNative.AddWeakLambda(this, [this]
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	});
	CreateButton->OnPressedNative.AddUObject(Room, &URoomSubsystem::HostRoom);
	JoinButton->OnPressedNative.AddUObject(this, &ThisClass::JoinRoom);
	CodeBox->OnTextCommitted.AddDynamic(this, &ThisClass::HandleCodeCommitted);
	PlayBackButton->OnPressedNative.AddUObject(this, &ThisClass::ShowPage, EPage::Title);
	CreditsBackButton->OnPressedNative.AddUObject(this, &ThisClass::ShowPage, EPage::Title);
	LinkedInButton->OnPressedNative.AddStatic(&OpenLink, LinkedInURL);
	ItchButton->OnPressedNative.AddStatic(&OpenLink, ItchURL);
	ShowPage(EPage::Title);
}

void UMainMenuWidget::ShowPage(EPage Page)
{
	Pages->SetActiveWidgetIndex(static_cast<int32>(Page));
}

void UMainMenuWidget::JoinRoom()
{
	GetGameInstance()->GetSubsystem<URoomSubsystem>()->JoinRoom(CodeBox->GetText().ToString());
}

void UMainMenuWidget::HandleCodeCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter)
	{
		JoinRoom();
	}
}

void UMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const URoomSubsystem* Room = GetGameInstance()->GetSubsystem<URoomSubsystem>();
	MessageText->SetText(Room->GetMessage());
	CreateButton->SetIsEnabled(!Room->IsBusy());
	JoinButton->SetIsEnabled(!Room->IsBusy());
}
