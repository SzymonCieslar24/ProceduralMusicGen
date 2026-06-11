#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"

#include "MusicTestGameInstance.generated.h"

UCLASS()
class PROCEDURALMUSICGEN_API UMusicTestGameInstance : public UGameInstance
{
	GENERATED_BODY()
public:
    TArray<int32> AlgorithmOrder;

    int32 CurrentTestPhase = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Badania")
    FString SessionPrefix;

    virtual void Init() override;
};
