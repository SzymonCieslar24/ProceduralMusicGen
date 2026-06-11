#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "HealthTestZone.generated.h"

class UBoxComponent;

UCLASS()
class PROCEDURALMUSICGEN_API AHealthTestZone : public AActor
{
	GENERATED_BODY()
	
public:	
	AHealthTestZone();

protected:
	virtual void BeginPlay() override;

public:	
	virtual void Tick(float DeltaTime) override;

    UFUNCTION(BlueprintImplementableEvent, Category = "Testing")
    void OnHealthChangeTriggered(AActor* TargetActor, float Amount);

public:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    UBoxComponent* TriggerZone;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Testing")
    float HealthChangeAmount = -1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Testing")
    float TickInterval = 2.0f;

private:
    UFUNCTION()
    void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

    void ApplyHealthChange();

    FTimerHandle HealthTimerHandle;
    AActor* OverlappingPlayer = nullptr;

};
