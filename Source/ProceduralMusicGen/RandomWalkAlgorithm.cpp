#include "RandomWalkAlgorithm.h"

TArray<FProceduralNote> URandomWalkAlgorithm::GenerateSequence(int32 SequenceLength, const TArray<int32>& AvailableScale)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ProceduralAudio_RandomWalkAlgorithm);

    double StartTime = FPlatformTime::Seconds();

    TArray<FProceduralNote> ResultSequence;
    if (AvailableScale.Num() == 0 || SequenceLength <= 0)
        return ResultSequence;

    FRandomStream Stream;
    Stream.Initialize(FPlatformTime::Cycles());

    CurrentIndex = FMath::Clamp(CurrentIndex, 0, AvailableScale.Num() - 1);

    const float CalmWeights[4] = { 0.05f, 0.25f, 0.40f, 0.30f };
    const float DangerWeights[4] = { 0.75f, 0.20f, 0.05f, 0.0f };

    const float PossibleDurations[4] = { 0.25f, 0.5f, 0.75f, 1.0f };
    float DurationWeights[4];

    for (int32 i = 0; i < 4; i++)
    {
        DurationWeights[i] = FMath::Lerp(CalmWeights[i], DangerWeights[i], Intensity);
    }

    for (int32 i = 0; i < SequenceLength; i++)
    {
        FProceduralNote NewNote;

        if (Stream.FRand() < RestProbability)
        {
            NewNote.Pitch = -1;
            NewNote.Duration = 0.25f;
            NewNote.Velocity = 0.0f;
            ResultSequence.Add(NewNote);
            continue;
        }

        int32 Step = Stream.RandRange(-2, 2);
        CurrentIndex = FMath::Clamp(CurrentIndex + Step, 0, AvailableScale.Num() - 1);
        NewNote.Pitch = AvailableScale[CurrentIndex];

        if (Stream.FRand() < OctaveJumpProbability)
        {
            float OctaveRoll = Stream.FRand();
            if (OctaveRoll < 0.10f)
                NewNote.OctaveOffset = -1;
            else if (OctaveRoll < 0.45f)
                NewNote.OctaveOffset = 1;
            else
                NewNote.OctaveOffset = 0;
        }
        else
        {
            NewNote.OctaveOffset = 0;
        }

        float DurRoll = Stream.FRand();
        float Cumulative = 0.0f;
        NewNote.Duration = PossibleDurations[0];
        for (int32 d = 0; d < 4; d++)
        {
            Cumulative += DurationWeights[d];
            if (DurRoll <= Cumulative)
            {
                NewNote.Duration = PossibleDurations[d];
                break;
            }
        }

        bool bIsDownbeat = (i % 4 == 0);
        bool bIsStrongBeat = (i % 2 == 0);

        if (bIsDownbeat)
            NewNote.Velocity = Stream.FRandRange(0.90f, 1.00f);
        else if (bIsStrongBeat)
            NewNote.Velocity = Stream.FRandRange(0.60f, 0.75f);
        else
            NewNote.Velocity = Stream.FRandRange(0.35f, 0.55f);

        NewNote.ArticulationGap = Stream.FRandRange(0.02f, 0.08f);

        ResultSequence.Add(NewNote);
    }

    LastGenerationTimeMs = static_cast<float>(
        (FPlatformTime::Seconds() - StartTime) * 1000.0);

    TotalGenerationTimeMs += LastGenerationTimeMs;
    GenerationCount++;

    return NormalizeToMeasures(ResultSequence);
}