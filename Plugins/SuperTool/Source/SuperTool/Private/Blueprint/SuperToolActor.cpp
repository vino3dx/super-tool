#include "SuperToolActor.h"

ASuperToolActor::ASuperToolActor()
{
	// 所有 Super Tool Actor 均采用事件 / 按需定时器驱动，默认禁用 Tick 以节省性能
	PrimaryActorTick.bCanEverTick = false;
}
