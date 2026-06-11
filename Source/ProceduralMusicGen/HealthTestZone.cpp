#include "HealthTestZone.h"

#include "Components/BoxComponent.h"
#include "TimerManager.h"

AHealthTestZone::AHealthTestZone()
{
    PrimaryActorTick.bCanEverTick = false;

    TriggerZone = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerZone"));
    RootComponent = TriggerZone;

    TriggerZone->SetCollisionProfileName(TEXT("Trigger"));
    TriggerZone->SetBoxExtent(FVector(150.0f, 150.0f, 50.0f));
}

void AHealthTestZone::BeginPlay()
{
    Super::BeginPlay();

    TriggerZone->OnComponentBeginOverlap.AddDynamic(this, &AHealthTestZone::OnOverlapBegin);
    TriggerZone->OnComponentEndOverlap.AddDynamic(this, &AHealthTestZone::OnOverlapEnd);
}

void AHealthTestZone::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

void AHealthTestZone::OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    if (OtherActor && OtherActor != this)
    {
        OverlappingPlayer = OtherActor;

        GetWorldTimerManager().SetTimer(HealthTimerHandle, this, &AHealthTestZone::ApplyHealthChange, TickInterval, true);
    }
}

void AHealthTestZone::OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    if (OtherActor && OtherActor == OverlappingPlayer)
    {
        GetWorldTimerManager().ClearTimer(HealthTimerHandle);
        OverlappingPlayer = nullptr;
    }
}

void AHealthTestZone::ApplyHealthChange()
{
    if (!OverlappingPlayer) return;

    OnHealthChangeTriggered(OverlappingPlayer, HealthChangeAmount);
}

