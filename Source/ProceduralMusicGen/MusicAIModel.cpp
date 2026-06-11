#include "MusicAIModel.h"

void UMusicAIModel::PostInitProperties()
{
    Super::PostInitProperties();

    if (HasAnyFlags(RF_ClassDefaultObject) || IsTemplate())
        return;

    InitializeModel();
}

bool UMusicAIModel::LoadVocabularyJson(const FString& FileName)
{
    FString JsonFilePath = FPaths::ProjectContentDir() + TEXT("AI_Data/") + FileName;
    FString JsonString;

    if (!FFileHelper::LoadFileToString(JsonString, *JsonFilePath))
        return false;

    TSharedPtr<FJsonObject> JsonObject;
    TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(JsonString);

    if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
    {
        for (const TPair<FString, TSharedPtr<FJsonValue>>& Elem : JsonObject->Values)
        {
            if (Elem.Value->Type == EJson::Number)
            {
                int32 TokenID = Elem.Value->AsNumber();
                FString TokenStr = Elem.Key;

                FPrecomputedToken PreToken;

                if (TokenStr.StartsWith(TEXT("Rest_")))
                {
                    PreToken.Type = EMusicTokenType::Rest;
                }
                else if (TokenStr.StartsWith(TEXT("Pitch_")))
                {
                    PreToken.Type = EMusicTokenType::Pitch;
                    FString Prefix, ValStr;
                    TokenStr.Split(TEXT("_"), &Prefix, &ValStr);
                    PreToken.PitchValue = FCString::Atoi(*ValStr);
                }
                else if (TokenStr.StartsWith(TEXT("Duration_")))
                {
                    PreToken.Type = EMusicTokenType::Duration;
                    FString Prefix, ValStr;
                    TokenStr.Split(TEXT("_"), &Prefix, &ValStr);

                    TArray<FString> TimeParts;
                    ValStr.ParseIntoArray(TimeParts, TEXT("."));

                    if (TimeParts.Num() == 3)
                    {
                        float Beats = FCString::Atof(*TimeParts[0]);
                        float Frames = FCString::Atof(*TimeParts[1]);
                        float Resolution = FCString::Atof(*TimeParts[2]);
                        if (Resolution > 0.0f)
                            PreToken.DurationValue = Beats + (Frames / Resolution);
                    }
                    else
                    {
                        PreToken.DurationValue = FCString::Atof(*ValStr);
                    }
                }

                ParsedVocabulary.Add(TokenID, PreToken);
            }
        }
    }
    return true;
}

void UMusicAIModel::InitializeModel()
{
    if (ModelInstance.IsValid() || !ModelData) return;

    TWeakInterfacePtr<INNERuntimeCPU> Runtime =
        UE::NNE::GetRuntime<INNERuntimeCPU>(FString("NNERuntimeORTCpu"));

    if (!Runtime.IsValid())
        return;

    TSharedPtr<UE::NNE::IModelCPU> Model = Runtime->CreateModelCPU(ModelData);
    if (!Model.IsValid())
        return;

    ModelInstance = Model->CreateModelInstanceCPU();
    if (!ModelInstance.IsValid())
        return;

    TArray<UE::NNE::FTensorShape> InputShapesToSet = {
        UE::NNE::FTensorShape::Make({1, 256})
    };

    if (ModelInstance->SetInputTensorShapes(InputShapesToSet) !=
        UE::NNE::IModelInstanceRunSync::ESetInputTensorShapesStatus::Ok)
    {
        return;
    }

    TConstArrayView<UE::NNE::FTensorShape> OutputShapes =
        ModelInstance->GetOutputTensorShapes();

    if (OutputShapes.Num() == 0)
        return;

    CachedInputVolume = 256;
    uint32 OutputVolume = OutputShapes[0].Volume();
    CachedVocabSize = static_cast<int32>(OutputVolume) / CachedInputVolume;
    CachedLastTokenOffset = (CachedInputVolume - 1) * CachedVocabSize;

    OutputLogits.SetNumUninitialized(OutputVolume);
    ContextWindow.Init(0, CachedInputVolume);

    LoadVocabularyJson(TEXT("UE5_Vocab_Waski.json"));
}

float UMusicAIModel::ComputeVelocity(int32 NoteIndex, int32 Pitch, int32 PreviousPitch) const
{
    float BaseVelocity = 0.75f;

    if (NoteIndex % 4 == 0)
        BaseVelocity = 0.90f;

    if (PreviousPitch > 0 && FMath::Abs(Pitch - PreviousPitch) >= 5)
        BaseVelocity = FMath::Min(BaseVelocity + 0.10f, 1.0f);

    BaseVelocity += FMath::RandRange(-0.05f, 0.05f);
    BaseVelocity += (Intensity * 0.20f);

    return FMath::Clamp(BaseVelocity, 0.30f, 1.0f);
}

void UMusicAIModel::AddChordNotes(TArray<FProceduralNote>& Sequence) const
{
    if (Sequence.Num() < 2) return;

    const TArray<int32> HarmonicIntervals = { 3, 4, 7, 9 };

    TArray<FProceduralNote> Result;
    Result.Reserve(Sequence.Num() + 8);

    for (int32 i = 0; i < Sequence.Num(); i++)
    {
        Result.Add(Sequence[i]);

        if (Sequence[i].Pitch == -1 || Sequence[i].bIsChordNote)
            continue;

        if (i + 1 < Sequence.Num() && Sequence[i + 1].Pitch != -1)
        {
            int32 Interval = FMath::Abs(Sequence[i + 1].Pitch - Sequence[i].Pitch);

            if (HarmonicIntervals.Contains(Interval) && FMath::FRand() < ChordProbability)
            {
                FProceduralNote ChordNote;
                ChordNote.Pitch = Sequence[i + 1].Pitch;
                ChordNote.Duration = Sequence[i].Duration;
                ChordNote.Velocity = Sequence[i].Velocity * 0.75f;
                ChordNote.OctaveOffset = 0;
                ChordNote.ArticulationGap = 0.0f;
                ChordNote.bIsChordNote = true;

                Result.Add(ChordNote);
            }
        }
    }

    Sequence = MoveTemp(Result);
}

TArray<FProceduralNote> UMusicAIModel::GenerateSequence(
    int32 SequenceLength,
    const TArray<int32>& AvailableScale)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(ProceduralAudio_AIMusic);

    double StartTime = FPlatformTime::Seconds();

    TArray<FProceduralNote> GeneratedSequence;

    if (!ModelInstance.IsValid())
        return GeneratedSequence;
    if (AvailableScale.Num() == 0)
        return GeneratedSequence;
    if (ParsedVocabulary.Num() == 0)
        return GeneratedSequence;

    if (ContextWindow.Num() < CachedInputVolume)
    {
        ContextWindow.InsertZeroed(0, CachedInputVolume - ContextWindow.Num());
    }
    else if (ContextWindow.Num() > CachedInputVolume)
    {
        ContextWindow.RemoveAt(0, ContextWindow.Num() - CachedInputVolume);
    }

    int32 PendingPitch = -2;
    int32 FailsafeCounter = 0;
    int32 PreviousPitch = -1;
    int32 NoteCount = 0;

    TArray<UE::NNE::FTensorBindingCPU> InputBindings;
    InputBindings.SetNumUninitialized(1);

    TArray<UE::NNE::FTensorBindingCPU> OutputBindings;
    OutputBindings.SetNumUninitialized(1);
    OutputBindings[0].Data = OutputLogits.GetData();
    OutputBindings[0].SizeInBytes = OutputLogits.Num() * sizeof(float);

    while (GeneratedSequence.Num() < SequenceLength && FailsafeCounter < SequenceLength * 10)
    {
        if (bAbortGeneration)
            break;

        FailsafeCounter++;

        InputBindings[0].Data = ContextWindow.GetData();
        InputBindings[0].SizeInBytes = ContextWindow.Num() * sizeof(int32);

        if (static_cast<int32>(ModelInstance->RunSync(InputBindings, OutputBindings)) != 0)
            break;

        int32 LookbackWindow = FMath::Max(0, ContextWindow.Num() - 16);
        for (int32 i = LookbackWindow; i < ContextWindow.Num(); ++i)
        {
            int32 RecentTokenID = ContextWindow[i];
            if (RecentTokenID >= 0 && RecentTokenID < CachedVocabSize)
            {
                float& LogitToPenalize = OutputLogits[CachedLastTokenOffset + RecentTokenID];
                if (LogitToPenalize > 0.0f)
                    LogitToPenalize /= RepetitionPenalty;
                else
                    LogitToPenalize *= RepetitionPenalty;
            }
        }

        float MaxLogit = OutputLogits[CachedLastTokenOffset] / Temperature;
        for (int32 i = 0; i < CachedVocabSize; ++i)
        {
            float L = OutputLogits[CachedLastTokenOffset + i] / Temperature;
            if (L > MaxLogit) MaxLogit = L;
        }

        float SumExp = 0.0f;
        TArray<float> Probabilities;
        Probabilities.SetNumUninitialized(CachedVocabSize);

        for (int32 i = 0; i < CachedVocabSize; ++i)
        {
            float E = FMath::Exp(
                (OutputLogits[CachedLastTokenOffset + i] / Temperature) - MaxLogit);
            Probabilities[i] = E;
            SumExp += E;
        }

        float RandomPoint = FMath::FRand() * SumExp;
        float CumulativeProb = 0.0f;
        int32 BestTokenID = 0;

        for (int32 i = 0; i < CachedVocabSize; ++i)
        {
            CumulativeProb += Probabilities[i];
            if (RandomPoint <= CumulativeProb)
            {
                BestTokenID = i;
                break;
            }
        }

        ContextWindow.RemoveAt(0);
        ContextWindow.Add(BestTokenID);

        FPrecomputedToken* FoundToken = ParsedVocabulary.Find(BestTokenID);
        if (!FoundToken) continue;

        switch (FoundToken->Type)
        {
        case EMusicTokenType::Ignored:
            continue;

        case EMusicTokenType::Rest:
            PendingPitch = -1;
            break;

        case EMusicTokenType::Pitch:
        {
            int32 RawPitch = FoundToken->PitchValue;
            int32 BestPitch = AvailableScale[0];
            int32 BestDist = INT32_MAX;

            for (int32 ScalePitch : AvailableScale)
            {
                int32 Dist = FMath::Abs(RawPitch - ScalePitch);
                if (Dist < BestDist)
                {
                    BestDist = Dist;
                    BestPitch = ScalePitch;
                }
            }
            PendingPitch = BestPitch;
            break;
        }

        case EMusicTokenType::Duration:
            if (PendingPitch != -2)
            {
                FProceduralNote NewNote;
                NewNote.Pitch = PendingPitch;

                float RawDuration = FoundToken->DurationValue;

                if (Intensity > 0.6f && RawDuration >= 0.5f)
                    RawDuration *= 0.5f;

                NewNote.Duration = RawDuration;
                NewNote.OctaveOffset = 0;
                NewNote.ArticulationGap = (Intensity > 0.8f) ? 0.05f : 0.0f;
                NewNote.bIsChordNote = false;
                NewNote.Velocity = (PendingPitch != -1)
                    ? ComputeVelocity(NoteCount, PendingPitch, PreviousPitch)
                    : 0.0f;

                GeneratedSequence.Add(NewNote);

                if (PendingPitch != -1)
                {
                    PreviousPitch = PendingPitch;
                    NoteCount++;
                }

                PendingPitch = -2;
            }
            break;
        }
    }

    AddChordNotes(GeneratedSequence);

    LastGenerationTimeMs = static_cast<float>(
        (FPlatformTime::Seconds() - StartTime) * 1000.0);

    TotalGenerationTimeMs += LastGenerationTimeMs;
    GenerationCount++;

    return NormalizeToMeasures(GeneratedSequence);
}