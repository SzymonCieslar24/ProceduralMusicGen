#include "ProceduralMusicManager.h"

#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

#include "MusicTestGameInstance.h"
#include "MusicPlayerController.h"
#include "MarkovAlgorithm.h"
#include "GrammarAlgorithm.h"

AProceduralMusicManager::AProceduralMusicManager()
{
    PrimaryActorTick.bCanEverTick = false;

    SynthComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("SynthComponent"));
    RootComponent = SynthComponent;
    SynthComponent->bAutoActivate = false;
}

void AProceduralMusicManager::BeginPlay()
{
    Super::BeginPlay();

    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(
        UGameplayStatics::GetGameInstance(GetWorld()));

    if (GameInst)
    {
        int32 CurrentAlgorithmID = GameInst->AlgorithmOrder[GameInst->CurrentTestPhase];
        SetActiveAlgorithm(CurrentAlgorithmID);
    }

    if (ActiveScale.Num() == 0)
        ActiveScale = CalmScale;

    bFirstPhraseReady = false;

    TWeakObjectPtr<AProceduralMusicManager> WeakThis(this);
    TStrongObjectPtr<UMusicAlgorithmBase> StrongAlgo(ActiveAlgorithm);
    int32 SeqLen = ActiveAlgorithm->GetPreferredSequenceLength();

    BackgroundGenerationTask = Async(EAsyncExecution::Thread,
        [WeakThis, LocalScale = ActiveScale, StrongAlgo, SeqLen]()
        {
            if (!WeakThis.IsValid() || !StrongAlgo.IsValid()) return;

            TArray<FProceduralNote> PreGenerated =
                StrongAlgo->GenerateSequence(SeqLen, LocalScale);

            AsyncTask(ENamedThreads::GameThread,
                [WeakThis, PreGenerated]()
                {
                    if (WeakThis.IsValid())
                    {
                        WeakThis->OnFirstPhraseReady(PreGenerated);
                    }
                });
        });
}

void AProceduralMusicManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ActiveAlgorithm)
        ActiveAlgorithm->bAbortGeneration = true;

    if (BackgroundGenerationTask.IsValid() && !BackgroundGenerationTask.IsReady())
        BackgroundGenerationTask.Wait();

    Super::EndPlay(EndPlayReason);
}

void AProceduralMusicManager::OnFirstPhraseReady(TArray<FProceduralNote> PreGeneratedPhrase)
{
    CurrentPhrase = PreGeneratedPhrase;
    bFirstPhraseReady = true;
}

void AProceduralMusicManager::SetActiveAlgorithm(int32 AlgorithmID)
{
    if (!AvailableAlgorithms.IsValidIndex(AlgorithmID))
        return;

    if (AvailableAlgorithms[AlgorithmID] == nullptr)
        return;

    ActiveAlgorithm = NewObject<UMusicAlgorithmBase>(this, AvailableAlgorithms[AlgorithmID]);
}

void AProceduralMusicManager::StartMusic()
{
    if (!ActiveAlgorithm)
        return;

    BPM = ActiveAlgorithm->GetPreferredBPM();

    CurrentNoteIndex = 0;
    CurrentMeasureIndex = 0;
    CurrentMeasureTime = 0.0f;
    NextPhrase.Empty();
    bIsGeneratingNextPhrase = false;
    bFirstPhraseReady = false;
    PreviousAlgorithm = ActiveAlgorithm;
    PreviousBPM = BPM;

    if (!SynthComponent->IsPlaying())
        SynthComponent->Play();

    GetWorldTimerManager().SetTimer(
        MetronomeTimerHandle, this,
        &AProceduralMusicManager::PlayNextNote, 0.1f, false);

    DrumTickCounter = 0;
    GetWorldTimerManager().SetTimer(
        DrumTimerHandle, this,
        &AProceduralMusicManager::PlayDrumTick, (60.0f / BPM) / 2.0f, false);
}

void AProceduralMusicManager::PlayNextNote()
{
    if (bForceImmediateRegenerate)
    {
        bForceImmediateRegenerate = false;

        if (!bIsGeneratingNextPhrase)
        {
            bIsGeneratingNextPhrase = true;

            TWeakObjectPtr<AProceduralMusicManager> WeakThis(this);
            TStrongObjectPtr<UMusicAlgorithmBase> StrongAlgo(ActiveAlgorithm);
            int32 SeqLen = ActiveAlgorithm->GetPreferredSequenceLength();

            BackgroundGenerationTask = Async(EAsyncExecution::Thread,
                [WeakThis, LocalScale = ActiveScale, StrongAlgo, SeqLen]()
                {
                    if (!WeakThis.IsValid() || !StrongAlgo.IsValid()) return;

                    TArray<FProceduralNote> NewNotes =
                        StrongAlgo->GenerateSequence(SeqLen, LocalScale);

                    AsyncTask(ENamedThreads::GameThread,
                        [WeakThis, NewNotes]()
                        {
                            if (WeakThis.IsValid())
                            {
                                WeakThis->NextPhrase = NewNotes;
                                WeakThis->bIsGeneratingNextPhrase = false;
                            }
                        });
                });
        }
    }

    if (ActiveAlgorithm != PreviousAlgorithm)
    {
        if (ActiveAlgorithm)
        {
            BPM = ActiveAlgorithm->GetPreferredBPM();
        }
        CurrentNoteIndex = CurrentPhrase.Num() > 0 ? CurrentPhrase.Num() : 32;
        PreviousAlgorithm = ActiveAlgorithm;
    }

    int32 HalfWayPoint = CurrentPhrase.Num() > 0 ? CurrentPhrase.Num() / 2 : 16;

    if (CurrentNoteIndex >= HalfWayPoint && !bIsGeneratingNextPhrase && NextPhrase.Num() == 0 && ActiveAlgorithm)
    {
        bIsGeneratingNextPhrase = true;

        TWeakObjectPtr<AProceduralMusicManager> WeakThis(this);
        TStrongObjectPtr<UMusicAlgorithmBase> StrongAlgo(ActiveAlgorithm);
        int32 SeqLen = ActiveAlgorithm->GetPreferredSequenceLength();

        BackgroundGenerationTask = Async(EAsyncExecution::Thread, [WeakThis, LocalScale = ActiveScale, StrongAlgo, SeqLen]()
            {
                if (!WeakThis.IsValid() || !StrongAlgo.IsValid()) return;

                TArray<FProceduralNote> PreparedNotes = StrongAlgo->GenerateSequence(SeqLen, LocalScale);

                AsyncTask(ENamedThreads::GameThread, [WeakThis, PreparedNotes]()
                    {
                        if (WeakThis.IsValid())
                        {
                            WeakThis->NextPhrase = PreparedNotes;
                            WeakThis->bIsGeneratingNextPhrase = false;
                        }
                    });
            });
    }

    if (CurrentNoteIndex >= CurrentPhrase.Num())
    {
        if (NextPhrase.Num() > 0)
        {
            CurrentPhrase = NextPhrase;
            NextPhrase.Empty();
            CurrentNoteIndex = 0;
        }
        else
        {
            GetWorldTimerManager().SetTimer(MetronomeTimerHandle, this, &AProceduralMusicManager::PlayNextNote, 0.1f, false);
            return;
        }
    }

    if (!CurrentPhrase.IsValidIndex(CurrentNoteIndex))
    {
        GetWorldTimerManager().ClearTimer(MetronomeTimerHandle);
        return;
    }

    FProceduralNote NoteToPlay = CurrentPhrase[CurrentNoteIndex];

    if (NoteToPlay.bIsChordNote)
    {
        if (NoteToPlay.Pitch != -1 && SynthComponent && SynthComponent->IsPlaying())
        {
            int32 FinalPitch = FMath::Clamp(
                NoteToPlay.Pitch + NoteToPlay.OctaveOffset * 12, 21, 108);

            SynthComponent->SetFloatParameter(FName("ChordNote"),
                static_cast<float>(FinalPitch));
            SynthComponent->SetFloatParameter(FName("Velocity"),
                NoteToPlay.Velocity);
            SynthComponent->SetTriggerParameter(FName("PlayChord"));
        }

        CurrentNoteIndex++;

        GetWorldTimerManager().SetTimer(MetronomeTimerHandle, this,
            &AProceduralMusicManager::PlayNextNote, 0.02f, false);
        return;
    }

    if (NoteToPlay.Pitch != -1 && SynthComponent && SynthComponent->IsPlaying())
    {
        int32 FinalPitch = FMath::Clamp(NoteToPlay.Pitch + NoteToPlay.OctaveOffset * 12, 21, 108);

        float FinalVelocity = FMath::Clamp(NoteToPlay.Velocity, 0.0f, 1.0f);

        SynthComponent->SetFloatParameter(FName("MidiNote"), static_cast<float>(FinalPitch));
        SynthComponent->SetFloatParameter(FName("Velocity"), FinalVelocity);
        SynthComponent->SetFloatParameter(FName("ArticulationGap"), NoteToPlay.ArticulationGap);
        SynthComponent->SetTriggerParameter(FName("PlayNote"));
    }

    CurrentMeasureTime += NoteToPlay.Duration;
    if (CurrentMeasureTime >= 4.0f - 0.01f)
    {
        CurrentMeasureTime = 0.0f;
        CurrentMeasureIndex++;
    }

    CurrentNoteIndex++;

    float BaseBeatDuration = 60.0f / BPM;
    float NextBeatDuration = BaseBeatDuration * NoteToPlay.Duration;
    float TimeJitter = FMath::RandRange(-0.008f, 0.008f) * (100.0f / BPM);
    NextBeatDuration += TimeJitter;
    NextBeatDuration = FMath::Max(0.01f, NextBeatDuration);

    GetWorldTimerManager().SetTimer(MetronomeTimerHandle, this, &AProceduralMusicManager::PlayNextNote, NextBeatDuration, false);
}

void AProceduralMusicManager::TransposePhaseToScale(
    TArray<FProceduralNote>& Phrase,
    const TArray<int32>& NewScale)
{
    if (NewScale.Num() == 0) return;

    for (FProceduralNote& Note : Phrase)
    {
        if (Note.Pitch == -1 || Note.bIsChordNote) continue;

        int32 BestPitch = NewScale[0];
        int32 BestDist = INT32_MAX;

        for (int32 ScalePitch : NewScale)
        {
            for (int32 Oct = -1; Oct <= 1; Oct++)
            {
                int32 Candidate = ScalePitch + Oct * 12;
                int32 Dist = FMath::Abs(Note.Pitch - Candidate);
                if (Dist < BestDist)
                {
                    BestDist = Dist;
                    BestPitch = Candidate;
                }
            }
        }

        Note.Pitch = FMath::Clamp(BestPitch, 21, 108);
    }
}

void AProceduralMusicManager::SetMusicIntensity(float IntensityLevel)
{
    IntensityLevel = FMath::Clamp(IntensityLevel, 0.0f, 1.0f);

    if (ActiveAlgorithm)
        ActiveAlgorithm->Intensity = IntensityLevel;

    float PreferredBPM = ActiveAlgorithm ? ActiveAlgorithm->GetPreferredBPM() : 100.0f;
    BPM = FMath::Lerp(PreferredBPM * 0.75f, PreferredBPM * 1.25f, IntensityLevel);

    if (SynthComponent && SynthComponent->IsPlaying())
    {
        SynthComponent->SetFloatParameter(FName("Intensity"), IntensityLevel);
        SynthComponent->SetFloatParameter(FName("InBPM"), BPM);
    }

    if (FMath::Abs(BPM - PreviousBPM) / FMath::Max(PreviousBPM, 1.0f) > 0.05f)
    {
        if (GetWorldTimerManager().IsTimerActive(MetronomeTimerHandle))
        {
            float TimeRemaining = GetWorldTimerManager().GetTimerRemaining(MetronomeTimerHandle);

            float NewBeatDuration = 60.0f / BPM;

            if (TimeRemaining > NewBeatDuration)
            {
                GetWorldTimerManager().SetTimer(
                    MetronomeTimerHandle, this,
                    &AProceduralMusicManager::PlayNextNote,
                    NewBeatDuration, false);
            }
        }

        if (GetWorldTimerManager().IsTimerActive(DrumTimerHandle))
        {
            GetWorldTimerManager().SetTimer(
                DrumTimerHandle, this,
                &AProceduralMusicManager::PlayDrumTick,
                (60.0f / BPM) / 2.0f, false);
        }

        PreviousBPM = BPM;
    }
}

void AProceduralMusicManager::PlayDrumTick()
{
    if (!SynthComponent || !SynthComponent->IsPlaying()) return;

    float CurrentIntensity = ActiveAlgorithm ? ActiveAlgorithm->Intensity : 0.0f;
    bool bIsFullBeat = (DrumTickCounter % 2 == 0);
    bool bIsMeasureStart = (DrumTickCounter % 8 == 0);

    if (bIsFullBeat)
        SynthComponent->SetTriggerParameter(FName("PlayDrum"));

    if (ActiveScale.Num() > 0)
    {
        static const TArray<int32> CalmProgression = { 0, 4, 5, 3 };
        static const TArray<int32> DangerProgression = { 0, 5, 2, 6 };

        const TArray<int32>& ActiveProgression =
            (CurrentIntensity > 0.6f) ? DangerProgression : CalmProgression;

        int32 ChordStep = CurrentMeasureIndex % ActiveProgression.Num();
        int32 ScaleDegree = ActiveProgression[ChordStep];

        ScaleDegree = FMath::Min(ScaleDegree, ActiveScale.Num() - 1);
        int32 RootNote = ActiveScale[ScaleDegree];

        SynthComponent->SetFloatParameter(FName("BassNote"),
            static_cast<float>(RootNote - 24));

        SynthComponent->SetFloatParameter(FName("HarmonicTension"),
            (ScaleDegree == 4 || ScaleDegree == 6) ? 1.0f : 0.0f);
    }

    if (CurrentIntensity > 0.6f)
    {
        if (bIsFullBeat)
            SynthComponent->SetTriggerParameter(FName("PlayBass"));
    }
    else
    {
        if (bIsMeasureStart)
            SynthComponent->SetTriggerParameter(FName("PlayBass"));
    }

    DrumTickCounter++;

    float NextTickTime = (60.0f / BPM) / 2.0f;
    GetWorldTimerManager().SetTimer(DrumTimerHandle, this,
        &AProceduralMusicManager::PlayDrumTick, NextTickTime, false);
}
void AProceduralMusicManager::UpdatePlayerHealth(float CurrentHealth)
{
    bool bScaleChanged = false;

    if (CurrentHealth <= 4.0f)
    {
        if (ActiveScale != DangerScale)
        {
            ActiveScale = DangerScale;
            bScaleChanged = true;
        }
    }
    else
    {
        if (ActiveScale != CalmScale)
        {
            ActiveScale = CalmScale;
            bScaleChanged = true;
        }
    }

    if (bScaleChanged)
    {
        TransposePhaseToScale(CurrentPhrase, ActiveScale);
        TransposePhaseToScale(NextPhrase, ActiveScale);

        bForceImmediateRegenerate = true;

        if (UGrammarAlgorithm* Grammar = Cast<UGrammarAlgorithm>(ActiveAlgorithm))
        {
            Grammar->InvalidateMotifs();
        }
    }

    if (SynthComponent && SynthComponent->IsPlaying())
    {
        SynthComponent->SetFloatParameter(FName("PlayerHealth"), CurrentHealth);
    }
}