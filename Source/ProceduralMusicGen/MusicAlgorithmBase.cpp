#include "MusicAlgorithmBase.h"

TArray<FProceduralNote> UMusicAlgorithmBase::NormalizeToMeasures(const TArray<FProceduralNote>& RawNotes)
{
    TArray<FProceduralNote> Normalized;
    float CurrentMeasureTime = 0.0f;
    const float MeasureLimit = 4.0f;

    for (const FProceduralNote& Note : RawNotes)
    {
        if (Note.bIsChordNote)
        {
            if (Normalized.Num() > 0)
                Normalized.Add(Note);
            continue;
        }

        float RemainingInMeasure = MeasureLimit - CurrentMeasureTime;

        if (Note.Duration > RemainingInMeasure + KINDA_SMALL_NUMBER)
        {
            if (RemainingInMeasure > KINDA_SMALL_NUMBER)
            {
                FProceduralNote TrimmedNote = Note;
                TrimmedNote.Duration = RemainingInMeasure;
                TrimmedNote.bIsChordNote = false;
                Normalized.Add(TrimmedNote);
            }
            CurrentMeasureTime = 0.0f;

            float Overflow = Note.Duration - RemainingInMeasure;
            if (Overflow > KINDA_SMALL_NUMBER)
            {
                FProceduralNote ContinuationNote = Note;
                ContinuationNote.Duration = FMath::Min(Overflow, MeasureLimit);
                ContinuationNote.bIsChordNote = false;
                Normalized.Add(ContinuationNote);
                CurrentMeasureTime = ContinuationNote.Duration;

                if (FMath::IsNearlyEqual(CurrentMeasureTime, MeasureLimit))
                    CurrentMeasureTime = 0.0f;
            }
        }
        else
        {
            Normalized.Add(Note);
            CurrentMeasureTime += Note.Duration;

            if (FMath::IsNearlyEqual(CurrentMeasureTime, MeasureLimit))
                CurrentMeasureTime = 0.0f;
        }
    }

    bool bLastRealNoteLeftOpenMeasure = CurrentMeasureTime > KINDA_SMALL_NUMBER;
    if (bLastRealNoteLeftOpenMeasure)
    {
        FProceduralNote Rest;
        Rest.Pitch = -1;
        Rest.Duration = MeasureLimit - CurrentMeasureTime;
        Rest.Velocity = 0.0f;
        Rest.bIsChordNote = false;
        Normalized.Add(Rest);
    }

    return Normalized;
}