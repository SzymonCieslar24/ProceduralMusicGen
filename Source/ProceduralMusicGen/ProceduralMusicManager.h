#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Async/Future.h"
#include "Components/AudioComponent.h"

#include "MusicAlgorithmBase.h"

#include "ProceduralMusicManager.generated.h"

USTRUCT(BlueprintType)
struct FHarmonicChord
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TArray<int32> Notes;

    bool operator==(const FHarmonicChord& Other) const
    {
        return Notes == Other.Notes;
    }
};

UCLASS()
class PROCEDURALMUSICGEN_API AProceduralMusicManager : public AActor
{
	GENERATED_BODY()
	
public:	
	AProceduralMusicManager();

protected:
	virtual void BeginPlay() override;

public:
    UPROPERTY(EditAnywhere, Instanced, Category = "Music Generation")
    UMusicAlgorithmBase* ActiveAlgorithm;

    UPROPERTY()
    UMusicAlgorithmBase* PreviousAlgorithm = nullptr;

    UPROPERTY(EditAnywhere, Category = "Procedural Music | Algorithms")
    TArray<TSubclassOf<UMusicAlgorithmBase>> AvailableAlgorithms;

    UFUNCTION(BlueprintCallable, Category = "Procedural Music")
    void SetActiveAlgorithm(int32 AlgorithmID);

    UPROPERTY(EditAnywhere, Category = "Music Generation|Scales")
    TArray<int32> CalmScale = { 60, 62, 64, 65, 67, 69, 70 };

    UPROPERTY(EditAnywhere, Category = "Music Generation|Scales")
    TArray<int32> DangerScale = { 60, 61, 64, 65, 67, 68, 70 };

    TArray<int32> ActiveScale = { 60, 62, 64, 65, 67, 69, 70 };

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Audio")
    UAudioComponent* SynthComponent;

    UPROPERTY(EditAnywhere, Category = "Music Generation|Playback")
    float BPM = 100.0f;

    float PreviousBPM = 0.0f;

    UFUNCTION(BlueprintCallable, Category = "Music Generation")
    void StartMusic();

    UFUNCTION(BlueprintCallable, Category = "Music Generation|Dynamic")
    void SetMusicIntensity(float IntensityLevel);

    UFUNCTION(BlueprintCallable, Category = "Music Generation|Dynamic")
    void UpdatePlayerHealth(float CurrentHealth);

private:
    FTimerHandle MetronomeTimerHandle;
    TArray<FProceduralNote> CurrentPhrase;
    int32 CurrentNoteIndex = 0;

    FTimerHandle DrumTimerHandle;
    int32 DrumTickCounter = 0;
    void PlayDrumTick();

    float CurrentMeasureTime = 0.0f;
    int32 CurrentMeasureIndex = 0;

    bool bForceImmediateRegenerate = false;

    TArray<FProceduralNote> NextPhrase;
    bool bIsGeneratingNextPhrase = false;

    TArray<FProceduralNote> SavedTheme;

    int32 PhraseCounter = 0;

    bool bFirstPhraseReady = false;

    void OnFirstPhraseReady(TArray<FProceduralNote> PreGeneratedPhrase);

    void PlayNextNote();

    void TransposePhaseToScale(TArray<FProceduralNote>& Phrase,
        const TArray<int32>& NewScale);

    TFuture<void> BackgroundGenerationTask;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
