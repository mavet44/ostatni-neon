#include "UI/QuestTrackerWidget.h"
#include "Components/TextBlock.h"

void UQuestTrackerWidget::SetQuests(const TArray<FLastNeonQuestState>& Quests)
{
	CurrentQuests = Quests;
	RebuildText();
}

void UQuestTrackerWidget::SetCollapsed(bool bCollapsed)
{
	bIsCollapsed = bCollapsed;
	RebuildText();
}

void UQuestTrackerWidget::RebuildText()
{
	if (!QuestText)
	{
		return;
	}
	if (bIsCollapsed)
	{
		QuestText->SetText(FText::FromString(TEXT("ZADANIA ▸")));
		return;
	}

	FString Text = TEXT("ZADANIA\n");
	for (const FLastNeonQuestState& Quest : CurrentQuests)
	{
		if (Quest.bCompleted)
		{
			continue;
		}
		Text += FString::Printf(TEXT("◆ %s\n  %s\n"), *Quest.Title, *Quest.Objective);
	}
	QuestText->SetText(FText::FromString(Text));
}
