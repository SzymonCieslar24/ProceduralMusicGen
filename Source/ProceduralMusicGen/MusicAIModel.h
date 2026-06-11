#pragma once

#include "CoreMinimal.h"
#include "NNE.h"
#include "NNERuntimeCPU.h"
#include "NNEModelData.h"

#include "MusicAlgorithmBase.h"

#include "MusicAIModel.generated.h"

UENUM()
enum class EMusicTokenType : uint8
{
    Ignored,
    Rest,
    Pitch,
    Duration
};

struct FPrecomputedToken
{
    EMusicTokenType Type = EMusicTokenType::Ignored;
    int32 PitchValue = -1;
    float DurationValue = 0.0f;
};

UCLASS()
class PROCEDURALMUSICGEN_API UMusicAIModel : public UMusicAlgorithmBase
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "AI Model")
    UNNEModelData* ModelData;

    UPROPERTY(EditAnywhere, Category = "AI Model | Sampling", meta = (ClampMin = "0.5", ClampMax = "2.5"))
    float Temperature = 1.35f;

    UPROPERTY(EditAnywhere, Category = "AI Model | Sampling", meta = (ClampMin = "1.0", ClampMax = "2.0"))
    float RepetitionPenalty = 1.25f;

    UPROPERTY(EditAnywhere, Category = "AI Model | Harmony", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float ChordProbability = 0.30f;

    virtual TArray<FProceduralNote> GenerateSequence(int32 SequenceLength, const TArray<int32>& AvailableScale) override;
    virtual float GetPreferredBPM() const override { return 100.0f; }

    virtual void PostInitProperties() override;

private:
    TSharedPtr<UE::NNE::IModelInstanceCPU> ModelInstance;
    TMap<int32, FPrecomputedToken> ParsedVocabulary;
    TArray<int32> ContextWindow;
    TArray<float> OutputLogits;

    int32 CachedVocabSize = 0;
    int32 CachedLastTokenOffset = 0;
    int32 CachedInputVolume = 0;

    void InitializeModel();
    bool LoadVocabularyJson(const FString& FileName);

    void AddChordNotes(TArray<FProceduralNote>& Sequence) const;

    float ComputeVelocity(int32 NoteIndex, int32 Pitch, int32 PreviousPitch) const;
};