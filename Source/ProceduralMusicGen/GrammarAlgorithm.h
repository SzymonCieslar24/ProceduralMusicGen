#pragma once

#include "CoreMinimal.h"

#include "MusicAlgorithmBase.h"

#include "GrammarAlgorithm.generated.h"

UCLASS()
class PROCEDURALMUSICGEN_API UGrammarAlgorithm : public UMusicAlgorithmBase
{
    GENERATED_BODY()

public:
    virtual TArray<FProceduralNote> GenerateSequence(int32 SequenceLength, const TArray<int32>& AvailableScale) override;

    void InvalidateMotifs();

    UPROPERTY(EditAnywhere, Category = "Grammar", meta = (ClampMin = "2", ClampMax = "8"))
    int32 MotifLength = 4;

private:
    void ComposeMotifs(const TArray<int32>& AvailableScale);

    FProceduralNote MakeNote(int32 Pitch, float Duration, float Velocity, float ArticulationGap = 0.0f);

    TArray<FProceduralNote> TransposeMotif(const TArray<FProceduralNote>& Motif,
        int32 TransposeSteps,
        const TArray<int32>& AvailableScale) const;

    TArray<FProceduralNote> MotifA;
    TArray<FProceduralNote> MotifB;
    TArray<FProceduralNote> MotifC;

    float CachedIntensity = -1.0f;
    TArray<int32> CachedScale;
    bool bMotifsComposed = false;

    int32 GrammarPosition = 0;
    int32 MotifNotePosition = 0;
    int32 RepeatCount = 0;
};