#include "LastNeonSaveGame.h"
#include "Kismet/GameplayStatics.h"

FString ULastNeonSaveGame::GetSlotNameForUser(const FString& InUsername)
{
	return FString::Printf(TEXT("LastNeon_%s"), *InUsername);
}

bool ULastNeonSaveGame::SaveProgressForUser(const FString& InUsername, ULastNeonSaveGame* SaveData)
{
	if (!SaveData)
	{
		return false;
	}
	SaveData->Username = InUsername;
	SaveData->SavedAt = FDateTime::Now();
	return UGameplayStatics::SaveGameToSlot(SaveData, GetSlotNameForUser(InUsername), 0);
}

ULastNeonSaveGame* ULastNeonSaveGame::LoadProgressForUser(const FString& InUsername)
{
	const FString Slot = GetSlotNameForUser(InUsername);
	if (!UGameplayStatics::DoesSaveGameExist(Slot, 0))
	{
		return nullptr;
	}
	return Cast<ULastNeonSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
}
