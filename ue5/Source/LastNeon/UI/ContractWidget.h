#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ContractTypes.h"
#include "ContractWidget.generated.h"

class UTextBlock;
class UContractComponent;

/**
 * UI kontraktów kariery: tablica łowców nagród i zlecenia gildii
 * zabójców. Przezroczysty monochromatyczny interfejs (decyzja Wiktora)
 * z atomowymi ornamentami NEON-a (orbitale jako separatory sekcji).
 * Widget jest bazą C++ pod Blueprint: tekst buduje RebuildText,
 * przyciski Blueprint wołają AcceptContract/CompleteContract.
 */
UCLASS()
class LASTNEON_API UContractWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Wiąże widget z komponentem kontraktów gracza i odświeża listę. */
	UFUNCTION(BlueprintCallable, Category = "HUD|Contract")
	void BindToPlayer(AActor* Player);

	/** Zakładka: false = tablica łowców, true = gildia zabójców. */
	UFUNCTION(BlueprintCallable, Category = "HUD|Contract")
	void SetGuildTab(bool bGuildTab);

	UFUNCTION(BlueprintCallable, Category = "HUD|Contract")
	void AcceptContract(FName ContractId);

	UFUNCTION(BlueprintCallable, Category = "HUD|Contract")
	void CompleteContract(FName ContractId);

	UFUNCTION(BlueprintCallable, Category = "HUD|Contract")
	void RefreshContracts();

protected:
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ContractText;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CareerText;

private:
	UFUNCTION()
	void HandleContractsUpdated();

	void RebuildText();
	FString BuildContractLine(const FContract& Contract) const;

	TWeakObjectPtr<UContractComponent> Contracts;
	bool bGuildTab = false;
};
