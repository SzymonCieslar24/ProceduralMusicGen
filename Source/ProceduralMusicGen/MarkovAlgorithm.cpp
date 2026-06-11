#include "MarkovAlgorithm.h"

int32 UMarkovAlgorithm::SampleNextStep(
    int32 PrevInterval1,
    int32 PrevInterval2,
    int32 CurrentScaleIndex,
    int32 ScaleSize,
    int32 InNotePosition,
    FRandomStream& Stream) const
{
    static const TArray<int32> Steps = { -4, -3, -2, -1, 0, 1, 2, 3, 4 };

    float Bias = 0.0f;

    if (PrevInterval1 > 0 && PrevInterval2 > 0)
        Bias = -1.5f;
    else if (PrevInterval1 < 0 && PrevInterval2 < 0)
        Bias = 1.5f;
    else if (PrevInterval1 > 0)
        Bias = -0.8f; 
    else if (PrevInterval1 < 0)
        Bias = 0.8f;

    const bool bIsPreCadence =
        (InNotePosition > 0) &&
        (InNotePosition % PhraseLengthBeats == PhraseLengthBeats - 1);

    if (bIsPreCadence && CurrentScaleIndex != 0)
    {
        float TonicBias = -static_cast<float>(CurrentScaleIndex)
            / static_cast<float>(FMath::Max(ScaleSize - 1, 1));
        Bias += TonicBias * TonicGravityStrength;
    }

    const bool bIsDownbeat = (InNotePosition % 4 == 0);

    if (bIsDownbeat && ScaleSize > 4)
    {
        const int32 DistToTonic = CurrentScaleIndex;
        const int32 DistToDominant = FMath::Abs(CurrentScaleIndex - 4);

        float MetricBias;
        if (DistToTonic <= DistToDominant)
        {
            MetricBias = -static_cast<float>(DistToTonic) * 0.4f;
        }
        else
        {
            MetricBias = static_cast<float>(4 - CurrentScaleIndex) * 0.4f;
        }

        Bias += MetricBias * DownbeatGravityStrength;
    }

    const float Sigma = FMath::Lerp(SigmaCalm, SigmaDanger, Intensity);

    const bool bBlockRepeat = (Intensity > 0.7f);

    TArray<float> Weights;
    Weights.SetNumUninitialized(Steps.Num());
    float Sum = 0.0f;

    for (int32 i = 0; i < Steps.Num(); i++)
    {
        if (bBlockRepeat && Steps[i] == 0)
        {
            Weights[i] = 0.0f;
            continue;
        }
        const float x = (static_cast<float>(Steps[i]) - Bias) / Sigma;
        Weights[i] = FMath::Exp(-0.5f * x * x);
        Sum += Weights[i];
    }

    if (Sum <= KINDA_SMALL_NUMBER) return 0;

    const float Roll = Stream.FRand() * Sum;
    float Cumulative = 0.0f;
    for (int32 i = 0; i < Steps.Num(); i++)
    {
        Cumulative += Weights[i];
        if (Roll <= Cumulative)
            return Steps[i];
    }
    return 0;
}

float UMarkovAlgorithm::PickDuration(int32 ScaleIndex, FRandomStream& Stream) const
{
    const bool bIsStableNote = (ScaleIndex == 0 || ScaleIndex == 4);
    const float Roll = Stream.FRand();

    if (Intensity > 0.6f)
    {
        if (Roll < 0.60f) return 0.25f;
        if (Roll < 0.90f) return 0.50f;
        return 0.75f;
    }

    if (bIsStableNote)
    {
        if (Roll < 0.45f) return 1.00f;
        if (Roll < 0.75f) return 0.75f;
        if (Roll < 0.90f) return 0.50f;
        return 0.25f;
    }
    else
    {
        if (Roll < 0.35f) return 0.75f;
        if (Roll < 0.65f) return 1.00f;
        if (Roll < 0.85f) return 0.50f;
        return 0.25f;
    }
}

TArray<FProceduralNote> UMarkovAlgorithm::GenerateSequence(
    int32 SequenceLength,
    const TArray<int32>& AvailableScale)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ProceduralAudio_MarkovAlgorithm);

    const double StartTime = FPlatformTime::Seconds();

    TArray<FProceduralNote> Result;
    if (AvailableScale.Num() == 0 || SequenceLength <= 0)
        return Result;

    FRandomStream Stream;
    Stream.Initialize(FPlatformTime::Cycles());

    const int32 ScaleSize = AvailableScale.Num();

    if (bFirstNote)
    {
        CurrentIndex = Stream.RandRange(0, ScaleSize - 1);
        PreviousIndex = CurrentIndex;
        PrevPrevIndex = CurrentIndex;
        NotePosition = 0;
        bFirstNote = false;
    }

    for (int32 i = 0; i < SequenceLength; i++)
    {
        const int32 PrevInterval1 = CurrentIndex - PreviousIndex;
        const int32 PrevInterval2 = PreviousIndex - PrevPrevIndex;

        const int32 Step = SampleNextStep(
            PrevInterval1, PrevInterval2,
            CurrentIndex, ScaleSize,
            NotePosition,
            Stream
        );

        const int32 NextIndex = FMath::Clamp(CurrentIndex + Step, 0, ScaleSize - 1);

        FProceduralNote Note;

        const bool bCanBeRest = (i > 0) && (NotePosition % 4 != 0);
        if (bCanBeRest && Stream.FRand() < RestProbability)
        {
            Note.Pitch = -1;
            Note.Duration = 0.5f;
            Note.Velocity = 0.0f;
            Note.ArticulationGap = 0.0f;
            Note.OctaveOffset = 0;
            Note.bIsChordNote = false;
        }
        else
        {
            Note.Pitch = AvailableScale[CurrentIndex];
            Note.Duration = PickDuration(CurrentIndex, Stream);

            const bool bIsDownbeat = (NotePosition % 4 == 0);
            const bool bIsStrongBeat = (NotePosition % 2 == 0);

            if (bIsDownbeat)
                Note.Velocity = Stream.FRandRange(0.90f, 1.00f);
            else if (bIsStrongBeat)
                Note.Velocity = Stream.FRandRange(0.60f, 0.75f);
            else
                Note.Velocity = Stream.FRandRange(0.35f, 0.55f);

            Note.ArticulationGap = 0.0f;
            Note.OctaveOffset = 0;
            Note.bIsChordNote = false;
        }

        Result.Add(Note);

        PrevPrevIndex = PreviousIndex;
        PreviousIndex = CurrentIndex;
        CurrentIndex = NextIndex;
        NotePosition++;
    }

    LastGenerationTimeMs = static_cast<float>(
        (FPlatformTime::Seconds() - StartTime) * 1000.0);
    TotalGenerationTimeMs += LastGenerationTimeMs;
    GenerationCount++;

    return NormalizeToMeasures(Result);
}