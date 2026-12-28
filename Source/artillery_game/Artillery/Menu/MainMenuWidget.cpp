#include "MainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MenuStyle.h"
#include "RoomSubsystem.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "MainMenu"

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

	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;

	// A column on the left, so the level stays visible on the right.
	USizeBox* Column = WidgetTree->ConstructWidget<USizeBox>();
	Column->SetWidthOverride(760.0f);
	UOverlaySlot* ColumnSlot = Root->AddChildToOverlay(Column);
	ColumnSlot->SetHorizontalAlignment(HAlign_Left);
	ColumnSlot->SetVerticalAlignment(VAlign_Fill);

	UBorder* Panel = MenuStyle::MakePanel(*WidgetTree, MenuStyle::Background, FMargin(90.0f, 60.0f));
	Panel->SetVerticalAlignment(VAlign_Center);
	Column->AddChild(Panel);

	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	Panel->AddChild(Content);
	Pages = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	Content->AddChildToVerticalBox(Pages);
	MessageText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 18, MenuStyle::Accent);
	MessageText->SetAutoWrapText(true);
	Content->AddChildToVerticalBox(MessageText)->SetPadding(FMargin(0.0f, 24.0f, 0.0f, 0.0f));

	BuildTitlePage();
	BuildPlayPage();
	BuildCreditsPage();
	ShowPage(EPage::Title);
}

UVerticalBox* UMainMenuWidget::AddPage(const FText& Heading)
{
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>();
	Pages->AddChild(Page);
	UTextBlock* Title = MenuStyle::MakeText(*WidgetTree, Heading, 56, FLinearColor::White, true);
	Page->AddChildToVerticalBox(Title)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 40.0f));
	return Page;
}

UMenuButton* UMainMenuWidget::AddButton(UVerticalBox& Page, const FText& Text)
{
	UMenuButton* Button = UMenuButton::Make(*WidgetTree, Text, 24);
	Page.AddChildToVerticalBox(Button)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 14.0f));
	return Button;
}

void UMainMenuWidget::BuildTitlePage()
{
	UVerticalBox* Page = AddPage(LOCTEXT("Title", "ARTILLERY\nGAME"));

	UMenuButton* Play = AddButton(*Page, LOCTEXT("Play", "PLAY"));
	Play->SetHighlighted(true);
	Play->OnPressedNative.AddUObject(this, &UMainMenuWidget::ShowPage, EPage::Play);
	AddButton(*Page, LOCTEXT("Credits", "CREDITS"))->OnPressedNative.AddUObject(this, &UMainMenuWidget::ShowPage, EPage::Credits);
	AddButton(*Page, LOCTEXT("Exit", "EXIT"))->OnPressedNative.AddWeakLambda(this, [this]
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	});
}

void UMainMenuWidget::BuildPlayPage()
{
	UVerticalBox* Page = AddPage(LOCTEXT("PlayTitle", "PLAY"));
	URoomSubsystem* Room = GetGameInstance()->GetSubsystem<URoomSubsystem>();

	CreateButton = AddButton(*Page, LOCTEXT("CreateRoom", "CREATE A ROOM"));
	CreateButton->SetHighlighted(true);
	CreateButton->OnPressedNative.AddUObject(Room, &URoomSubsystem::HostRoom);

	Page->AddChildToVerticalBox(MenuStyle::MakeText(*WidgetTree, LOCTEXT("OrJoin", "Or join a friend's room with its code"), 18, MenuStyle::Muted))
		->SetPadding(FMargin(0.0f, 24.0f, 0.0f, 10.0f));

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Page->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 40.0f));

	CodeBox = WidgetTree->ConstructWidget<UEditableTextBox>();
	FEditableTextBoxStyle Style = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
	Style.SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 24));
	Style.SetPadding(FMargin(16.0f, 10.0f));
	CodeBox->WidgetStyle = Style;
	CodeBox->SetHintText(LOCTEXT("CodeHint", "ROOM CODE"));
	CodeBox->OnTextCommitted.AddDynamic(this, &UMainMenuWidget::HandleCodeCommitted);
	UHorizontalBoxSlot* CodeSlot = Row->AddChildToHorizontalBox(CodeBox);
	CodeSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	CodeSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f, 0.0f));

	JoinButton = UMenuButton::Make(*WidgetTree, LOCTEXT("Join", "JOIN"), 24);
	JoinButton->OnPressedNative.AddUObject(this, &UMainMenuWidget::JoinRoom);
	Row->AddChildToHorizontalBox(JoinButton);

	AddButton(*Page, LOCTEXT("Back", "BACK"))->OnPressedNative.AddUObject(this, &UMainMenuWidget::ShowPage, EPage::Title);
}

void UMainMenuWidget::BuildCreditsPage()
{
	UVerticalBox* Page = AddPage(LOCTEXT("CreditsTitle", "CREDITS"));

	const auto AddParagraph = [this, Page](const FText& Text, int32 Size, const FLinearColor& Color, bool bBold)
	{
		UTextBlock* Paragraph = MenuStyle::MakeText(*WidgetTree, Text, Size, Color, bBold);
		Paragraph->SetAutoWrapText(true);
		Page->AddChildToVerticalBox(Paragraph)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 20.0f));
	};
	AddParagraph(LOCTEXT("Author", "Made by Pedro Cavalcanti de Sousa"), 26, MenuStyle::Accent, true);
	AddParagraph(LOCTEXT("Study", "This is a study project for my portfolio. I am learning to make online games with Unreal Engine and C++, and I made this game for practice."), 19, FLinearColor::White, false);
	AddParagraph(LOCTEXT("NotFinished", "Please do not treat it as a finished product. I do not intend to make money from it."), 19, FLinearColor::White, false);

	AddButton(*Page, LOCTEXT("LinkedIn", "MY LINKEDIN"))->OnPressedNative.AddStatic(&OpenLink, LinkedInURL);
	AddButton(*Page, LOCTEXT("Itch", "MY PORTFOLIO ON ITCH.IO"))->OnPressedNative.AddStatic(&OpenLink, ItchURL);
	AddButton(*Page, LOCTEXT("Back", "BACK"))->OnPressedNative.AddUObject(this, &UMainMenuWidget::ShowPage, EPage::Title);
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

#undef LOCTEXT_NAMESPACE
