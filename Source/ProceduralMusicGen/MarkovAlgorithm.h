#pragma once

#include "CoreMinimal.h"

#include "MusicAlgorithmBase.h"

#include "MarkovAlgorithm.generated.h"


UCLASS()
class PROCEDURALMUSICGEN_API UMarkovAlgorithm : public UMusicAlgorithmBase
{
    GENERATED_BODY()

public:
    virtual TArray<FProceduralNote> GenerateSequence(
        int32 SequenceLength,
        const TArray<int32>& AvailableScale) override;

    UPROPERTY(EditAnywhere, Category = "Markov | Gaussian",
        meta = (ClampMin = "0.5", ClampMax = "3.0"))
    float SigmaCalm = 1.0f;

    UPROPERTY(EditAnywhere, Category = "Markov | Gaussian",
        meta = (ClampMin = "0.5", ClampMax = "4.0"))
    float SigmaDanger = 2.5f;

    UPROPERTY(EditAnywhere, Category = "Markov | Tonal Gravity",
        meta = (ClampMin = "0.0", ClampMax = "3.0"))
    float TonicGravityStrength = 1.5f;

    UPROPERTY(EditAnywhere, Category = "Markov | Tonal Gravity",
        meta = (ClampMin = "4", ClampMax = "16"))
    int32 PhraseLengthBeats = 8;

    UPROPERTY(EditAnywhere, Category = "Markov | Metric",
        meta = (ClampMin = "0.0", ClampMax = "2.0"))
    float DownbeatGravityStrength = 0.8f;

    UPROPERTY(EditAnywhere, Category = "Markov | Rhythm",
        meta = (ClampMin = "0.0", ClampMax = "0.4"))
    float RestProbability = 0.08f;

private:
    int32 SampleNextStep(
        int32 PrevInterval1,
        int32 PrevInterval2,
        int32 CurrentScaleIndex,
        int32 ScaleSize,
        int32 InNotePosition,
        FRandomStream& Stream) const;

    float PickDuration(int32 ScaleIndex, FRandomStream& Stream) const;

    int32 CurrentIndex = 0;
    int32 PreviousIndex = 0;
    int32 PrevPrevIndex = 0;
    int32 NotePosition = 0;
    bool  bFirstNote = true;
};