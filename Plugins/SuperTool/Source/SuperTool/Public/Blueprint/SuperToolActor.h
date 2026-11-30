#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SuperToolActor.generated.h"

/**
 * Abstract base Actor for all Super Tool placeable runtime tools (UDP, TCP, WebSocket, SerialPort, FileWatcher).
 * Exists primarily to group all Super Tool Actors together under "SuperToolActor" in the Blueprint Class picker.
 * 所有 Super Tool 可放置运行时工具 Actor（UDP、TCP、WebSocket、SerialPort、FileWatcher）的抽象基类。
 * 方便在「新建蓝图类 → 所有类」中展开 SuperToolActor 一览全部工具类。
 * 继承关系：ASuperToolActor -> AActor。
 * Inheritance: ASuperToolActor -> AActor.
 */
UCLASS(Abstract, Blueprintable)
class SUPERTOOL_API ASuperToolActor : public AActor
{
	GENERATED_BODY()

public:
	ASuperToolActor();
};
