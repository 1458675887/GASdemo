#include "DemoItemDefinition.h"
#include "DemoHealEffect.h"

FText UDemoItemDefinition::getStats() const
{
	return canUse() ? FText::Format(NSLOCTEXT("Items","HealStats","恢复 {0} 点生命值"), FText::AsNumber(healing)) : stats;
}

bool UDemoItemDefinition::canUse() const
{
	return useEffect && healing > 0.f;
}
