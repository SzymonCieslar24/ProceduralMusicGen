#include "GrammarAlgorithm.h"

static const TArray<int32> GrammarStructure = { 0, 1, 0, 2 };

FProceduralNote UGrammarAlgorithm::MakeNote(int32 Pitch, float Duration, float Velocity, float ArticulationGap)
{
    FProceduralNote Note;
    Note.Pitch = Pitch;
    Note.Duration = Duration;
    Note.Velocity = Velocity;
    Note.ArticulationGap = ArticulationGap;
    Note.OctaveOffset = 0;
    Note.bIsChordNote = false;
    return Note;
}

TArray<FProceduralNote> UGrammarAlgorithm::TransposeMotif(
    const TArray<FProceduralNote>& Motif,
    int32 TransposeSteps,
    const TArray<int32>& AvailableScale) const
{
    if (TransposeSteps == 0 || AvailableScale.Num() == 0)
        return Motif;

    TArray<FProceduralNote> Transposed = Motif;
    const int32 ScaleSize = AvailableScale.Num();

    for (FProceduralNote& Note : Transposed)
    {
        if (Note.Pitch == -1) continue;

        int32 NotePitchClass = Note.Pitch % 12;

        int32 FoundIndex = 0;
        int32 BestDist = INT32_MAX;
        for (int32 i = 0; i < ScaleSize; i++)
        {
            int32 Dist = FMath::Abs((AvailableScale[i] % 12) - NotePitchClass);
            Dist = FMath::Min(Dist, 12 - Dist);
            if (Dist < BestDist)
            {
                BestDist = Dist;
                FoundIndex = i;
            }
        }

        int32 NewIndex = (FoundIndex + TransposeSteps) % ScaleSize;
        int32 OctaveBase = (Note.Pitch / 12) * 12;
        int32 NewPitchClass = AvailableScale[NewIndex] % 12;
        Note.Pitch = FMath::Clamp(OctaveBase + NewPitchClass, 21, 108);
    }

    return Transposed;
}

void UGrammarAlgorithm::ComposeMotifs(const TArray<int32>& AvailableScale)
{
    FRandomStream Stream;
    Stream.Initialize(FPlatformTime::Cycles());

    const int32 Max = AvailableScale.Num() - 1;

    MotifA.Empty();
    MotifA.Add(MakeNote(AvailableScale[0], 1.0f, 1.0f, 0.0f));
    MotifA.Add(MakeNote(AvailableScale[Stream.RandRange(1, Max)], 0.75f, 0.80f, 0.0f));
    MotifA.Add(MakeNote(AvailableScale[Stream.RandRange(1, Max)], 0.25f, 0.65f, 0.05f));
    MotifA.Add(MakeNote(AvailableScale[FMath::Min(2, Max)], 1.0f, 0.85f, 0.0f));

    FProceduralNote OpeningChord;
    OpeningChord.Pitch = AvailableScale[FMath::Min(2, Max)];
    OpeningChord.Duration = 1.0f;
    OpeningChord.Velocity = 0.70f;
    OpeningChord.bIsChordNote = true;
    MotifA.Add(OpeningChord);
    MotifB.Empty();

    float BaseDur = FMath::Lerp(0.5f, 0.25f, Intensity);

    for (int32 i = 0; i < MotifLength; i++)
    {
        float StartVel = FMath::Lerp(0.45f, 0.70f, Intensity);
        float ProgressVelocity = FMath::Lerp(StartVel, 0.95f, static_cast<float>(i) / MotifLength);
        float Gap = FMath::Lerp(0.02f, 0.15f, Intensity);

        MotifB.Add(MakeNote(AvailableScale[Stream.RandRange(0, Max)], BaseDur, ProgressVelocity, Gap));
    }

    MotifC.Empty();
    MotifC.Add(MakeNote(AvailableScale[FMath::Min(3, Max)], 0.75f, 0.90f, 0.0f));
    MotifC.Add(MakeNote(AvailableScale[FMath::Min(1, Max)], 0.25f, 0.75f, 0.0f));
    MotifC.Add(MakeNote(AvailableScale[0], 1.0f, 0.95f, 0.0f));
    MotifC.Add(MakeNote(-1, 1.0f, 0.0f, 0.0f));

    CachedScale = AvailableScale;
    bMotifsComposed = true;
    GrammarPosition = 0;
    MotifNotePosition = 0;
    RepeatCount = 0;
}

void UGrammarAlgorithm::InvalidateMotifs()
{
    bMotifsComposed = false;
}

TArray<FProceduralNote> UGrammarAlgorithm::GenerateSequence(int32 SequenceLength, const TArray<int32>& AvailableScale)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ProceduralAudio_GrammarAlgorithm);

    double StartTime = FPlatformTime::Seconds();

    TArray<FProceduralNote> Result;
    if (AvailableScale.Num() < 2 || SequenceLength <= 0)
        return Result;

    if (!bMotifsComposed || CachedScale != AvailableScale || FMath::Abs(CachedIntensity - Intensity) > 0.15f)
    {
        ComposeMotifs(AvailableScale);
        CachedIntensity = Intensity;
    }

    const TArray<FProceduralNote> TransposedMotifA = TransposeMotif(MotifA, RepeatCount, AvailableScale);
    const TArray<TArray<FProceduralNote>> Motifs = { TransposedMotifA, MotifB, MotifC };

    while (Result.Num() < SequenceLength)
    {
        int32 StructureIndex = GrammarPosition % GrammarStructure.Num();
        int32 MotifID = GrammarStructure[StructureIndex];
        const TArray<FProceduralNote>& CurrentMotif = Motifs[MotifID];

        while (MotifNotePosition < CurrentMotif.Num() && Result.Num() < SequenceLength)
        {
            Result.Add(CurrentMotif[MotifNotePosition]);
            MotifNotePosition++;
        }

        if (MotifNotePosition >= CurrentMotif.Num())
        {
            GrammarPosition++;
            MotifNotePosition = 0;

            if (GrammarPosition % GrammarStructure.Num() == 0)
            {
                RepeatCount++;
                if (RepeatCount >= AvailableScale.Num())
                    RepeatCount = 0;
            }
        }
    }

    for (int32 i = 0; i < Result.Num(); i++)
    {
        if (Result[i].Pitch == -1) continue;

        float Position = static_cast<float>(i) / Result.Num();
        float DynamicMultiplier = 1.0f - 0.3f * FMath::Square(2.0f * Position - 1.0f);
        Result[i].Velocity = FMath::Clamp(Result[i].Velocity * DynamicMultiplier, 0.0f, 1.0f);
    }

    LastGenerationTimeMs = static_cast<float>(
        (FPlatformTime::Seconds() - StartTime) * 1000.0);

    TotalGenerationTimeMs += LastGenerationTimeMs;
    GenerationCount++;

    return NormalizeToMeasures(Result);
}