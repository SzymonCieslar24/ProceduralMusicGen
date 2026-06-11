#pragma once

#include "CoreMinimal.h"

#include "MusicAlgorithmBase.h"

#include "RandomWalkAlgorithm.generated.h"

UCLASS()
class PROCEDURALMUSICGEN_API URandomWalkAlgorithm : public UMusicAlgorithmBase
{
    GENERATED_BODY()

public:
    virtual TArray<FProceduralNote> GenerateSequence(int32 SequenceLength, const TArray<int32>& AvailableScale) override;
    virtual float GetPreferredBPM() const override { return 105.0f; }

    UPROPERTY(EditAnywhere, Category = "RandomWalk | Chaos", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float OctaveJumpProbability = 0.25f;

    UPROPERTY(EditAnywhere, Category = "RandomWalk | Chaos", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float RestProbability = 0.20f;

private:
    int32 CurrentIndex = 0;
};