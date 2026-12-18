// Copyright Epic Games, Inc. All Rights Reserved.

#include "Docking/DockingTypes.h"

DEFINE_LOG_CATEGORY(LogDocking);

const TCHAR* TTMDocking::ControlWord(EDockControl Control)
{
	switch (Control)
	{
	case EDockControl::StandBy:				return TEXT("STAND BY");
	case EDockControl::WaitingForOperator:	return TEXT("STAND BY (waiting for a docker)");
	case EDockControl::Manual:				return TEXT("YOU HAVE CONTROL");
	case EDockControl::Holding:				return TEXT("HOLDING (docker stepped away)");
	case EDockControl::Auto:				return TEXT("AUTO HAS CONTROL");
	case EDockControl::Tug:					return TEXT("TUG HAS CONTROL");
	case EDockControl::Refused:				return TEXT("BERTH CLOSED");
	case EDockControl::Latched:				return TEXT("LATCHED");
	default:								return TEXT("?");
	}
}
