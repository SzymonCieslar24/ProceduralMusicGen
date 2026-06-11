#include "MusicPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Kismet/GameplayStatics.h"

#include "MusicTestGameInstance.h"
#include "ProceduralMusicManager.h"

void AMusicPlayerController::BeginPlay()
{
    Super::BeginPlay();

    AProceduralMusicManager* MusicManager = Cast<AProceduralMusicManager>(
        UGameplayStatics::GetActorOfClass(GetWorld(),
            AProceduralMusicManager::StaticClass()));
}

void AMusicPlayerController::OnSamEvaluationSubmitted(float Valence, float Arousal, float Dominance)
{
    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(UGameplayStatics::GetGameInstance(GetWorld()));
    if (!GameInst) return;

    int32 EvaluatedAlgorithm = GameInst->AlgorithmOrder[GameInst->CurrentTestPhase];
    SaveDataToCSV(EvaluatedAlgorithm, Valence, Arousal, Dominance);

    AProceduralMusicManager* MusicManager = Cast<AProceduralMusicManager>(
        UGameplayStatics::GetActorOfClass(GetWorld(), AProceduralMusicManager::StaticClass()));

    if (MusicManager && MusicManager->ActiveAlgorithm)
    {
        auto avgTime = MusicManager->ActiveAlgorithm->TotalGenerationTimeMs / MusicManager->ActiveAlgorithm->GenerationCount;

        SavePerformanceDataToCSV(EvaluatedAlgorithm, avgTime);
    }

    GameInst->CurrentTestPhase++;

    bShowMouseCursor = false;
    SetInputMode(FInputModeGameOnly());
    UGameplayStatics::SetGamePaused(GetWorld(), false);

    if (GameInst->CurrentTestPhase < GameInst->AlgorithmOrder.Num())
    {
        UGameplayStatics::OpenLevel(GetWorld(), FName(*GetWorld()->GetName()));
    }
    else
    {
        UGameplayStatics::SetGamePaused(GetWorld(), true);
        bShowMouseCursor = true;

        ShowEndScreen();
    }
}

void AMusicPlayerController::NotifyEnemyKilled()
{
    KillsCount++;

    if (KillsCount >= KillsRequired)
    {
        ShowEvaluationUI();
    }
}

void AMusicPlayerController::ShowEvaluationUI()
{
    if (SamWidgetClass)
    {
        UGameplayStatics::SetGamePaused(GetWorld(), true);

        UUserWidget* SamWidget = CreateWidget<UUserWidget>(this, SamWidgetClass);
        if (SamWidget)
        {
            SamWidget->AddToViewport();

            bShowMouseCursor = true;
            FInputModeUIOnly InputMode;
            InputMode.SetWidgetToFocus(SamWidget->GetCachedWidget());
            SetInputMode(InputMode);
        }
    }
}

void AMusicPlayerController::SaveDataToCSV(int32 AlgorithmID, float Valence, float Arousal, float Dominance)
{
    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(UGameplayStatics::GetGameInstance(GetWorld()));
    if (!GameInst) return;

    FString DirectoryPath = FPaths::ProjectSavedDir() + TEXT("Badania/");
    FString FilePath = DirectoryPath + GameInst->SessionPrefix + TEXT("WynikiSAM.csv");

    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    if (!PlatformFile.DirectoryExists(*DirectoryPath))
    {
        PlatformFile.CreateDirectory(*DirectoryPath);
    }

    FString CsvLine = FString::Printf(TEXT("%d,%.2f,%.2f,%.2f\n"), AlgorithmID, Valence, Arousal, Dominance);

    FFileHelper::SaveStringToFile(CsvLine, *FilePath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
}

void AMusicPlayerController::SavePerformanceDataToCSV(
    int32 AlgorithmID,
    float GenerationTimeMs)
{
    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(UGameplayStatics::GetGameInstance(GetWorld()));
    if (!GameInst) return;

    FString DirectoryPath = FPaths::ProjectSavedDir() + TEXT("Badania/");
    FString FilePath = DirectoryPath + GameInst->SessionPrefix + TEXT("Wydajnosc.csv");

    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    if (!PlatformFile.DirectoryExists(*DirectoryPath))
    {
        PlatformFile.CreateDirectory(*DirectoryPath);
    }

    if (!PlatformFile.FileExists(*FilePath))
    {
        FString Header = TEXT("AlgorithmID,GenerationTimeMs\n");
        FFileHelper::SaveStringToFile(Header, *FilePath,
            FFileHelper::EEncodingOptions::AutoDetect,
            &IFileManager::Get(), FILEWRITE_Append);
    }

    FString CsvLine = FString::Printf(
        TEXT("%d,%.4f\n"),
        AlgorithmID,
        GenerationTimeMs
    );

    FFileHelper::SaveStringToFile(CsvLine, *FilePath,
        FFileHelper::EEncodingOptions::AutoDetect,
        &IFileManager::Get(), FILEWRITE_Append);
}


void AMusicPlayerController::SaveFightTimeToCSV(float fightTime)
{
    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(UGameplayStatics::GetGameInstance(GetWorld()));
    if (!GameInst) return;

    FString DirectoryPath = FPaths::ProjectSavedDir() + TEXT("Badania/");
    FString FilePath = DirectoryPath + GameInst->SessionPrefix + TEXT("StatystykiWalki.csv");

    int32 EvaluatedAlgorithm = GameInst->AlgorithmOrder[GameInst->CurrentTestPhase];

    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    if (!PlatformFile.DirectoryExists(*DirectoryPath))
    {
        PlatformFile.CreateDirectory(*DirectoryPath);
    }

    FString CurrentDate = FDateTime::Now().ToString();

    FString CsvLine = FString::Printf(TEXT("%d,%s,%.3f\n"), EvaluatedAlgorithm, *CurrentDate, fightTime);

    FFileHelper::SaveStringToFile(CsvLine, *FilePath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
}

void AMusicPlayerController::SaveDamageTakenToCSV(float damageAmount)
{
    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(UGameplayStatics::GetGameInstance(GetWorld()));
    if (!GameInst->AlgorithmOrder.IsValidIndex(GameInst->CurrentTestPhase))
    {
        UE_LOG(LogTemp, Warning, TEXT("SaveDamageTakenToCSV pominieto: CurrentTestPhase (%d) poza zakresem!"), GameInst->CurrentTestPhase);
        return;
    }

    FString DirectoryPath = FPaths::ProjectSavedDir() + TEXT("Badania/");
    FString FilePath = DirectoryPath + GameInst->SessionPrefix + TEXT("StatystykiObrazen.csv");

    int32 EvaluatedAlgorithm = GameInst->AlgorithmOrder[GameInst->CurrentTestPhase];

    IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
    if (!PlatformFile.DirectoryExists(*DirectoryPath))
    {
        PlatformFile.CreateDirectory(*DirectoryPath);
    }

    FString CurrentDate = FDateTime::Now().ToString();

    FString CsvLine = FString::Printf(TEXT("%d,%s,%.3f\n"), EvaluatedAlgorithm, *CurrentDate, damageAmount);

    FFileHelper::SaveStringToFile(CsvLine, *FilePath, FFileHelper::EEncodingOptions::AutoDetect, &IFileManager::Get(), FILEWRITE_Append);
}

FString AMusicPlayerController::GetMusicFileName()
{
    UMusicTestGameInstance* GameInst = Cast<UMusicTestGameInstance>(UGameplayStatics::GetGameInstance(GetWorld()));
    if (!GameInst) return FString("Error");

    int32 EvaluatedAlgorithm = GameInst->AlgorithmOrder[GameInst->CurrentTestPhase];

    FString FileName = GameInst->SessionPrefix + FString::Printf(TEXT("Music_%d"), EvaluatedAlgorithm);

    return FileName;
}