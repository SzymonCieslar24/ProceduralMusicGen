#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "MusicPlayerController.generated.h"

UCLASS()
class PROCEDURALMUSICGEN_API AMusicPlayerController : public APlayerController
{
	GENERATED_BODY()
	
public:
    UFUNCTION(BlueprintCallable, Category = "Procedural Music | Research")
    void OnSamEvaluationSubmitted(float Valence, float Arousal, float Dominance);

    UFUNCTION(BlueprintCallable)
    void NotifyEnemyKilled();

    UFUNCTION(BlueprintImplementableEvent, Category = "UI")
    void ShowEndScreen();

protected:
    virtual void BeginPlay() override;

private:
    int32 KillsCount = 0;
    const int32 KillsRequired = 6;

    void ShowEvaluationUI();

    UPROPERTY(EditAnywhere, Category = "UI")
    TSubclassOf<class UUserWidget> SamWidgetClass;

    void SaveDataToCSV(int32 AlgorithmID, float Valence, float Arousal, float Dominance);

    void SavePerformanceDataToCSV(int32 AlgorithmID, float avgGenerationTimeMs );

    UFUNCTION(BlueprintCallable, Category = "Game Statistics")
    void SaveFightTimeToCSV(float fightTime);

    UFUNCTION(BlueprintCallable, Category = "Game Statistics")
    void SaveDamageTakenToCSV(float damageAmount);

    UFUNCTION(BlueprintCallable, Category = "Game Statistics")
    FString GetMusicFileName();
};
