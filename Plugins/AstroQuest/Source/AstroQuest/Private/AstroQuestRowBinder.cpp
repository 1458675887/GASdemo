#include "AstroQuestRowBinder.h"
#include "AstroQuestWidget.h"

void UAstroQuestRowBinder::HandleClicked()
{
	if (Owner)
	{
		Owner->HandleSelect(QuestId);
	}
}

void UAstroQuestRowBinder::HandleAccept()
{
	if (Owner)
	{
		Owner->HandleAcceptId(QuestId);
	}
}

void UAstroQuestRowBinder::HandleClaim()
{
	if (Owner)
	{
		Owner->HandleClaimId(QuestId);
	}
}
