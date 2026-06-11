#pragma once

#include "CoreMinimal.h"
#include "HAL/ThreadSafeBool.h"
#include "UObject/NoExportTypes.h"

#include "MusicAlgorithmBase.generated.h"

USTRUCT(BlueprintType)
struct FProceduralNote
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 Pitch = 60;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float Duration = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float Velocity = 0.8f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 OctaveOffset = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float ArticulationGap = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool bIsChordNote = false;
};

UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced)
class PROCEDURALMUSICGEN_API UMusicAlgorithmBase : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Music")
    float Intensity = 0.0f;
    float LastGenerationTimeMs = 0.0f;
    float TotalGenerationTimeMs = 0.0f;
    int32 GenerationCount = 0;

    FThreadSafeBool bAbortGeneration = false;

    float GetAverageGenerationTimeMs() const
    {
        if (GenerationCount == 0) return 0.0f;
        return TotalGenerationTimeMs / static_cast<float>(GenerationCount);
    }

    virtual TArray<FProceduralNote> GenerateSequence(int32 SequenceLength, const TArray<int32>& AvailableScale)
    {
        return TArray<FProceduralNote>();
    }

    virtual float GetPreferredBPM() const { return 100.0f; }

    virtual int32 GetPreferredSequenceLength() const { return 32; }

    TArray<FProceduralNote> NormalizeToMeasures(const TArray<FProceduralNote>& RawNotes);
};