#include "UI/ResponsibilityWidget.h"
#include "Responsibility/ResponsibilitySubsystem.h"
#include "Components/TextBlock.h"
#include "Components/Button.h"
#include "Components/ComboBoxString.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	/** Kolor wiersza listy zależny od statusu decyzji. */
	FLinearColor StatusColor(EDecisionStatus Status)
	{
		switch (Status)
		{
		case EDecisionStatus::Evaluated: return FLinearColor(0.35f, 0.95f, 0.55f, 1.0f);
		case EDecisionStatus::ErrorDetected: return FLinearColor(1.0f, 0.35f, 0.4f, 1.0f);
		case EDecisionStatus::Corrected: return FLinearColor(0.4f, 0.8f, 1.0f, 1.0f);
		case EDecisionStatus::Pending:
		default: return FLinearColor(1.0f, 0.85f, 0.35f, 1.0f);
		}
	}
}

void UResponsibilityWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (EvaluateButton) EvaluateButton->OnClicked.AddDynamic(this, &UResponsibilityWidget::HandleEvaluateClicked);
	if (RefreshButton) RefreshButton->OnClicked.AddDynamic(this, &UResponsibilityWidget::HandleRefreshClicked);
	if (PrevButton) PrevButton->OnClicked.AddDynamic(this, &UResponsibilityWidget::HandlePrevClicked);
	if (NextButton) NextButton->OnClicked.AddDynamic(this, &UResponsibilityWidget::HandleNextClicked);
	if (DecisionCombo)
	{
		DecisionCombo->OnSelectionChanged.AddDynamic(this, &UResponsibilityWidget::HandleDecisionSelectionChanged);
	}

	if (UResponsibilitySubsystem* Responsibility = GetResponsibility())
	{
		BoundSubsystem = Responsibility;
		Responsibility->OnDecisionsUpdated.AddDynamic(this, &UResponsibilityWidget::HandleDecisionsUpdated);
		Responsibility->OnAuditUpdated.AddDynamic(this, &UResponsibilityWidget::HandleAuditUpdated);
		Responsibility->OnDecisionRegistered.AddDynamic(this, &UResponsibilityWidget::HandleDecisionRegistered);
		Responsibility->OnErrorsUpdated.AddDynamic(this, &UResponsibilityWidget::HandleErrorsUpdated);
		Responsibility->OnEvaluationCompleted.AddDynamic(this, &UResponsibilityWidget::HandleEvaluationCompleted);
	}

	if (TitleText)
	{
		TitleText->SetText(FText::FromString(TEXT("ALGORITHMIC RESPONSIBILITY — księga decyzji NEON-a")));
	}
	RefreshPanel();
	RequestFreshData();
}

void UResponsibilityWidget::NativeDestruct()
{
	if (UResponsibilitySubsystem* Responsibility = BoundSubsystem.Get())
	{
		Responsibility->OnDecisionsUpdated.RemoveDynamic(this, &UResponsibilityWidget::HandleDecisionsUpdated);
		Responsibility->OnAuditUpdated.RemoveDynamic(this, &UResponsibilityWidget::HandleAuditUpdated);
		Responsibility->OnDecisionRegistered.RemoveDynamic(this, &UResponsibilityWidget::HandleDecisionRegistered);
		Responsibility->OnErrorsUpdated.RemoveDynamic(this, &UResponsibilityWidget::HandleErrorsUpdated);
		Responsibility->OnEvaluationCompleted.RemoveDynamic(this, &UResponsibilityWidget::HandleEvaluationCompleted);
	}
	BoundSubsystem.Reset();
	Super::NativeDestruct();
}

UResponsibilitySubsystem* UResponsibilityWidget::GetResponsibility() const
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		return GameInstance->GetSubsystem<UResponsibilitySubsystem>();
	}
	return nullptr;
}

void UResponsibilityWidget::RequestFreshData()
{
	if (UResponsibilitySubsystem* Responsibility = GetResponsibility())
	{
		Responsibility->RequestAll();
	}
}

void UResponsibilityWidget::RefreshPanel()
{
	RebuildDecisionList();
	RefreshDetails();
	RefreshAudit();
	InvalidateLayoutAndVolatility();
}

void UResponsibilityWidget::RebuildDecisionList()
{
	UResponsibilitySubsystem* Responsibility = GetResponsibility();
	const FString PreviouslySelected = GetSelectedDecisionId();

	if (StatusText)
	{
		StatusText->SetText(FText::FromString(Responsibility
			? Responsibility->LastStatusText
			: TEXT("Podsystem odpowiedzialności niedostępny.")));
	}

	if (DecisionCombo)
	{
		DecisionCombo->ClearOptions();
	}
	if (DecisionRowsBox)
	{
		DecisionRowsBox->ClearChildren();
	}
	if (!Responsibility || Responsibility->CachedDecisions.IsEmpty())
	{
		SelectedIndex = INDEX_NONE;
		if (DecisionRowsBox)
		{
			UTextBlock* EmptyRow = NewObject<UTextBlock>(this);
			EmptyRow->SetText(FText::FromString(TEXT("Księga jest pusta — NEON nie podjął jeszcze decyzji objętych odpowiedzialnością.")));
			EmptyRow->SetAutoWrapText(true);
			DecisionRowsBox->AddChildToVerticalBox(EmptyRow);
		}
		return;
	}

	SelectedIndex = 0;
	for (int32 Index = 0; Index < Responsibility->CachedDecisions.Num(); ++Index)
	{
		const FResponsibilityDecision& Decision = Responsibility->CachedDecisions[Index];
		if (Decision.Id == PreviouslySelected)
		{
			SelectedIndex = Index;
		}
		const FString Line = UResponsibilitySubsystem::FormatDecisionSummaryLine(Decision);
		if (DecisionCombo)
		{
			DecisionCombo->AddOption(Line);
		}
		if (DecisionRowsBox)
		{
			UTextBlock* Row = NewObject<UTextBlock>(this);
			Row->SetText(FText::FromString((Index == SelectedIndex ? TEXT("▸ ") : TEXT("  ")) + Line));
			Row->SetAutoWrapText(true);
			Row->SetColorAndOpacity(FSlateColor(StatusColor(Decision.Status)));
			if (UVerticalBoxSlot* Slot = DecisionRowsBox->AddChildToVerticalBox(Row))
			{
				Slot->SetPadding(FMargin(2.0f, 1.0f));
			}
		}
	}
	if (DecisionCombo)
	{
		DecisionCombo->SetSelectedIndex(SelectedIndex);
	}

	bCachedChainValid = Responsibility->CachedAudit.bChainValid;
	CachedAccuracy = FMath::Clamp(1.0f - Responsibility->CachedAudit.ProjectionMeanAbsError, 0.0f, 1.0f);
	CachedPendingDue = Responsibility->CachedAudit.PendingDueIds.Num();
	CachedErrorCount = Responsibility->CachedAudit.ErrorCount;
	bCachedCoreReachable = Responsibility->bCoreReachable;
}

void UResponsibilityWidget::RefreshDetails()
{
	if (!DetailsText)
	{
		return;
	}
	UResponsibilitySubsystem* Responsibility = GetResponsibility();
	if (!Responsibility || SelectedIndex == INDEX_NONE
		|| !Responsibility->CachedDecisions.IsValidIndex(SelectedIndex))
	{
		DetailsText->SetText(FText::FromString(TEXT("Wybierz decyzję z listy, aby zobaczyć przesłanki, skutki, błąd i korektę.")));
		return;
	}
	DetailsText->SetText(FText::FromString(
		UResponsibilitySubsystem::FormatDecisionDetails(Responsibility->CachedDecisions[SelectedIndex])));
}

void UResponsibilityWidget::RefreshAudit()
{
	if (!AuditText)
	{
		return;
	}
	UResponsibilitySubsystem* Responsibility = GetResponsibility();
	AuditText->SetText(FText::FromString(Responsibility
		? Responsibility->GetAuditText()
		: TEXT("Audyt księgi niedostępny.")));
}

void UResponsibilityWidget::SetSelectedIndex(int32 NewIndex)
{
	UResponsibilitySubsystem* Responsibility = GetResponsibility();
	if (!Responsibility || Responsibility->CachedDecisions.IsEmpty())
	{
		SelectedIndex = INDEX_NONE;
		RefreshDetails();
		return;
	}
	SelectedIndex = FMath::Clamp(NewIndex, 0, Responsibility->CachedDecisions.Num() - 1);
	if (DecisionCombo)
	{
		DecisionCombo->SetSelectedIndex(SelectedIndex);
	}
	RebuildDecisionList();
	RefreshDetails();
}

void UResponsibilityWidget::SelectDecisionById(const FString& DecisionId)
{
	UResponsibilitySubsystem* Responsibility = GetResponsibility();
	if (!Responsibility)
	{
		return;
	}
	for (int32 Index = 0; Index < Responsibility->CachedDecisions.Num(); ++Index)
	{
		if (Responsibility->CachedDecisions[Index].Id == DecisionId)
		{
			SetSelectedIndex(Index);
			return;
		}
	}
}

FString UResponsibilityWidget::GetSelectedDecisionId() const
{
	UResponsibilitySubsystem* Responsibility = GetResponsibility();
	if (Responsibility && Responsibility->CachedDecisions.IsValidIndex(SelectedIndex))
	{
		return Responsibility->CachedDecisions[SelectedIndex].Id;
	}
	return FString();
}

void UResponsibilityWidget::HandleEvaluateClicked()
{
	if (UResponsibilitySubsystem* Responsibility = GetResponsibility())
	{
		// Ewaluacja wszystkich decyzji należnych (rdzeń + lokalne).
		Responsibility->RequestEvaluate(TEXT(""));
		Responsibility->EvaluateLocalDueDecisions();
		RefreshPanel();
	}
}

void UResponsibilityWidget::HandleRefreshClicked()
{
	RequestFreshData();
	RefreshPanel();
}

void UResponsibilityWidget::HandlePrevClicked()
{
	SetSelectedIndex(SelectedIndex - 1);
}

void UResponsibilityWidget::HandleNextClicked()
{
	SetSelectedIndex(SelectedIndex + 1);
}

void UResponsibilityWidget::HandleDecisionSelectionChanged(FString SelectedItem, ESelectInfo::Type SelectionType)
{
	if (DecisionCombo)
	{
		// SetSelectedIndex programowo też zgłasza zmianę — ignoruj
		// zdarzenie dla bieżącego indeksu, by uniknąć rekurencji.
		const int32 NewIndex = DecisionCombo->GetSelectedIndex();
		if (NewIndex != SelectedIndex)
		{
			SetSelectedIndex(NewIndex);
		}
	}
}

void UResponsibilityWidget::HandleDecisionsUpdated()
{
	RefreshPanel();
}

void UResponsibilityWidget::HandleAuditUpdated(FResponsibilityAudit Audit)
{
	RefreshAudit();
	if (UResponsibilitySubsystem* Responsibility = GetResponsibility())
	{
		bCachedChainValid = Audit.bChainValid;
		CachedAccuracy = FMath::Clamp(1.0f - Audit.ProjectionMeanAbsError, 0.0f, 1.0f);
		CachedPendingDue = Audit.PendingDueIds.Num();
		CachedErrorCount = Audit.ErrorCount;
		bCachedCoreReachable = Responsibility->bCoreReachable;
	}
	InvalidateLayoutAndVolatility();
}

void UResponsibilityWidget::HandleDecisionRegistered(FResponsibilityDecision Decision)
{
	RefreshPanel();
	SelectDecisionById(Decision.Id);
}

void UResponsibilityWidget::HandleErrorsUpdated()
{
	RefreshPanel();
}

void UResponsibilityWidget::HandleEvaluationCompleted(int32 EvaluatedCount)
{
	RefreshPanel();
}

int32 UResponsibilityWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
	if (!Brush || Size.X < 80.0f || Size.Y < 40.0f)
	{
		return LayerId + 1;
	}

	// Tło panelu admina: półprzezroczyste, czytelne na tle świata.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2D::ZeroVector)),
		Brush, ESlateDrawEffect::None, FLinearColor(0.01f, 0.05f, 0.08f, 0.58f));

	// Pasek nagłówka: turkus przy rdzeniu, bursztyn w trybie offline.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
		AllottedGeometry.ToPaintGeometry(FVector2D(Size.X, 3.0f), FSlateLayoutTransform(FVector2D::ZeroVector)),
		Brush, ESlateDrawEffect::None,
		bCachedCoreReachable ? FLinearColor(0.25f, 0.85f, 1.0f, 0.85f) : FLinearColor(1.0f, 0.7f, 0.25f, 0.85f));

	// Wskaźnik integralności łańcucha hashy (lewy dolny róg).
	const float IndicatorY = Size.Y - 14.0f;
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
		AllottedGeometry.ToPaintGeometry(FVector2D(10.0f, 10.0f), FSlateLayoutTransform(FVector2D(8.0f, IndicatorY))),
		Brush, ESlateDrawEffect::None,
		bCachedChainValid ? FLinearColor(0.35f, 0.95f, 0.55f, 0.95f) : FLinearColor(1.0f, 0.3f, 0.35f, 0.95f));

	// Pasek trafności projekcji Q-BRAIN (1 - średni błąd).
	const float BarLeft = 28.0f;
	const float BarWidth = FMath::Max(0.0f, Size.X - BarLeft - 16.0f);
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2,
		AllottedGeometry.ToPaintGeometry(FVector2D(BarWidth, 6.0f), FSlateLayoutTransform(FVector2D(BarLeft, IndicatorY + 2.0f))),
		Brush, ESlateDrawEffect::None, FLinearColor(0.2f, 0.25f, 0.3f, 0.8f));
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3,
		AllottedGeometry.ToPaintGeometry(FVector2D(BarWidth * CachedAccuracy, 6.0f), FSlateLayoutTransform(FVector2D(BarLeft, IndicatorY + 2.0f))),
		Brush, ESlateDrawEffect::None, FLinearColor(0.65f, 0.35f, 1.0f, 0.9f));

	// Znaczniki: błędy (czerwień) i decyzje należne (bursztyn), prawy róg.
	if (CachedErrorCount > 0)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3,
			AllottedGeometry.ToPaintGeometry(FVector2D(10.0f, 10.0f), FSlateLayoutTransform(FVector2D(Size.X - 24.0f, IndicatorY))),
			Brush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.3f, 0.35f, 0.95f));
	}
	if (CachedPendingDue > 0)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 3,
			AllottedGeometry.ToPaintGeometry(FVector2D(10.0f, 10.0f), FSlateLayoutTransform(FVector2D(Size.X - 40.0f, IndicatorY))),
			Brush, ESlateDrawEffect::None, FLinearColor(1.0f, 0.7f, 0.25f, 0.95f));
	}
	return LayerId + 4;
}
