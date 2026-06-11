#include "MusicTestGameInstance.h"

void UMusicTestGameInstance::Init()
{
    Super::Init();

    SessionPrefix = FDateTime::Now().ToString() + TEXT("_");

    AlgorithmOrder.Add(0);
    AlgorithmOrder.Add(1);
    AlgorithmOrder.Add(2);
    AlgorithmOrder.Add(3);

    int32 LastIndex = AlgorithmOrder.Num() - 1;
    for (int32 i = 0; i <= LastIndex; ++i)
    {
        int32 Index = FMath::RandRange(i, LastIndex);
        if (i != Index)
        {
            AlgorithmOrder.Swap(i, Index);
        }
    }
}