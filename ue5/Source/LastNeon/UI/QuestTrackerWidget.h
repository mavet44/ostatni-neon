#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LastNeonTypes.h"
#include "QuestTrackerWidget.generated.h"

class UTextBlock;

/** Tracker zadań przy lewej krawędzi ekranu (nie zasłania środka gry). */
UCLASS()
class LASTNEON_API UQuestTrackerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetQuests(const TArray<FLastNeonQuestState>& Quests);

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetCollapsed(bool bCollapsed);

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> QuestText;

private:
	bool bIsCollapsed = false;
	TArray<FLastNeonQuestState> CurrentQuests;
	void RebuildText();
};
