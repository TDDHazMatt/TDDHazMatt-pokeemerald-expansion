DayCareRanch_MapScripts::
	.byte 0

@ Pokemon Ranch Management Board NPC
ClientRequest_EventScript_BoardNPC::
	lock
	faceplayer
	msgbox DayCareRanch_Text_WelcomeToRanch, MSGBOX_DEFAULT
DayCareRanch_MainMenu:
	dynmultichoice 0, 0, FALSE, 5, 0, DYN_MULTICHOICE_CB_NONE, \
		DayCareRanch_Text_MenuManagePens, \
		DayCareRanch_Text_MenuCollectEggs, \
		DayCareRanch_Text_MenuCheckStatus, \
		DayCareRanch_Text_MenuExit
	switch VAR_RESULT
	case 0, DayCareRanch_EventScript_PenSelect
	case 1, DayCareRanch_EventScript_CollectAllEggs
	case 2, DayCareRanch_EventScript_CheckStatus
	case 3, DayCareRanch_EventScript_Exit
	case MULTI_B_PRESSED, DayCareRanch_EventScript_Exit
	end

@ ──────────────────────────────────────────────
@ Pen Selection Menu
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_PenSelect:
	msgbox DayCareRanch_Text_WhichPen, MSGBOX_DEFAULT
	dynmultichoice 0, 0, FALSE, 8, 0, DYN_MULTICHOICE_CB_NONE, \
		DayCareRanch_Text_Pen1, \
		DayCareRanch_Text_Pen2, \
		DayCareRanch_Text_Pen3, \
		DayCareRanch_Text_Pen4, \
		DayCareRanch_Text_Pen5, \
		DayCareRanch_Text_Pen6, \
		DayCareRanch_Text_Pen7, \
		DayCareRanch_Text_Pen8, \
		DayCareRanch_Text_MenuBack
	switch VAR_RESULT
	case MULTI_B_PRESSED, DayCareRanch_MainMenu
	case 8, DayCareRanch_MainMenu
	@ cases 0-7 fall through: VAR_RESULT = pen index
	setvar VAR_0x8004, 0
	copyvar VAR_0x8004, VAR_RESULT
	special RanchSetActiveSlot
	goto DayCareRanch_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Per-Pen Sub-Menu
@ Constants: NO_MONS=0, EGG_WAITING=1, ONE_MON=2, TWO_MONS=3
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_PenMenu:
	@ Get the pen state → VAR_RESULT, save for menu builder
	specialvar VAR_RESULT, RanchGetPenState
	copyvar VAR_0x8008, VAR_RESULT
	@ Show state-specific info before the menu
	switch VAR_0x8008
	case DAYCARE_NO_MONS, DayCareRanch_EventScript_PenInfo_Empty
	case DAYCARE_ONE_MON, DayCareRanch_EventScript_PenInfo_OneMon
	case DAYCARE_TWO_MONS, DayCareRanch_EventScript_PenInfo_TwoMons
	case DAYCARE_EGG_WAITING, DayCareRanch_EventScript_PenInfo_EggWaiting
	end

DayCareRanch_EventScript_PenInfo_Empty:
	msgbox DayCareRanch_Text_PenIsEmpty, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenuBuild
	end

DayCareRanch_EventScript_PenInfo_OneMon:
	special GetDaycareMonNicknames
	msgbox DayCareRanch_Text_PenHasOneMon, MSGBOX_DEFAULT
	setvar VAR_0x8004, 0
	call DayCareRanch_EventScript_DisplayLevelsGained
	goto DayCareRanch_EventScript_PenMenuBuild
	end

DayCareRanch_EventScript_PenInfo_TwoMons:
	special GetDaycareMonNicknames
	msgbox DayCareRanch_Text_PenHasTwoMons, MSGBOX_DEFAULT
	setvar VAR_0x8004, 0
	call DayCareRanch_EventScript_DisplayLevelsGained
	setvar VAR_0x8004, 1
	call DayCareRanch_EventScript_DisplayLevelsGained
	special SetDaycareCompatibilityString
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	goto DayCareRanch_EventScript_PenMenuBuild
	end

DayCareRanch_EventScript_PenInfo_EggWaiting:
	special GetDaycareMonNicknames
	msgbox DayCareRanch_Text_EggWaiting, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenuBuild
	end

@ ─── Shared dynamic menu builder ──────────────
DayCareRanch_EventScript_PenMenuBuild:
	@ --- Deposit: available when NO_MONS(0) or ONE_MON(2) ---
	goto_if_eq VAR_0x8008, DAYCARE_EGG_WAITING, DayCareRanch_EventScript_PenMenu_SkipDeposit
	goto_if_eq VAR_0x8008, DAYCARE_TWO_MONS, DayCareRanch_EventScript_PenMenu_SkipDeposit
	dynmultipush DayCareRanch_Text_MenuDeposit, 0
DayCareRanch_EventScript_PenMenu_SkipDeposit:
	@ --- Take Egg: available when EGG_WAITING(1) ---
	goto_if_ne VAR_0x8008, DAYCARE_EGG_WAITING, DayCareRanch_EventScript_PenMenu_SkipTakeEgg
	dynmultipush DayCareRanch_Text_MenuTakeEgg, 1
DayCareRanch_EventScript_PenMenu_SkipTakeEgg:
	@ --- Withdraw: available when not NO_MONS(0) ---
	goto_if_eq VAR_0x8008, DAYCARE_NO_MONS, DayCareRanch_EventScript_PenMenu_SkipWithdraw
	dynmultipush DayCareRanch_Text_MenuWithdraw, 2
DayCareRanch_EventScript_PenMenu_SkipWithdraw:
	@ --- Compatibility: available when TWO_MONS(3) ---
	goto_if_ne VAR_0x8008, DAYCARE_TWO_MONS, DayCareRanch_EventScript_PenMenu_SkipCompat
	dynmultipush DayCareRanch_Text_MenuCompatibility, 3
DayCareRanch_EventScript_PenMenu_SkipCompat:
	@ --- Assistant: available when slot purchased ---
	special RanchGetAssistantInfo
	goto_if_eq VAR_RESULT, 0, DayCareRanch_EventScript_PenMenu_SkipAssistant
	dynmultipush DayCareRanch_Text_MenuAssistant, 4
DayCareRanch_EventScript_PenMenu_SkipAssistant:
	@ --- Back: always ---
	dynmultipush DayCareRanch_Text_MenuBack, 5
	dynmultistack 0, 0, FALSE, 7, FALSE, 0, DYN_MULTICHOICE_CB_NONE
	switch VAR_RESULT
	case 0, DayCareRanch_EventScript_DepositMon
	case 1, DayCareRanch_EventScript_TakeEgg
	case 2, DayCareRanch_EventScript_WithdrawMon
	case 3, DayCareRanch_EventScript_CheckCompat
	case 4, DayCareRanch_EventScript_AssistantMenu
	case 5, DayCareRanch_EventScript_PenSelect
	case MULTI_B_PRESSED, DayCareRanch_EventScript_PenSelect
	end

@ ──────────────────────────────────────────────
@ Deposit a Pokemon
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_DepositMon:
	specialvar VAR_RESULT, CountPartyNonEggMons
	goto_if_eq VAR_RESULT, 1, DayCareRanch_EventScript_OnlyOneMon
	specialvar VAR_RESULT, CountPartyAliveNonEggMons
	goto_if_eq VAR_RESULT, 2, DayCareRanch_EventScript_OnlyTwoAliveMons
	msgbox DayCareRanch_Text_WhichMonToDeposit, MSGBOX_DEFAULT
	fadescreen FADE_TO_BLACK
	special ChooseSendDaycareMon
	waitstate
	goto_if_eq VAR_0x8004, PARTY_NOTHING_CHOSEN, DayCareRanch_EventScript_PenMenu
	specialvar VAR_RESULT, CountPartyAliveNonEggMons_IgnoreVar0x8004Slot
	goto_if_eq VAR_RESULT, 0, DayCareRanch_EventScript_OnlyOneAliveMon
	specialvar VAR_0x8005, GetSelectedMonNicknameAndSpecies
	waitse
	playmoncry VAR_0x8005, CRY_MODE_NORMAL
	msgbox DayCareRanch_Text_WellLookAfterYourMon, MSGBOX_DEFAULT
	waitmoncry
	special StoreSelectedPokemonInDaycare
	callnative UpdateFollowingPokemon
	incrementgamestat GAME_STAT_USED_DAYCARE
	@ Check if pen now accepts another
	specialvar VAR_RESULT, RanchGetPenState
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, DayCareRanch_EventScript_OfferSecondDeposit
	@ Pen is full, go back
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_OfferSecondDeposit:
	msgbox DayCareRanch_Text_DepositAnother, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, DayCareRanch_EventScript_DepositMon
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_OnlyOneMon:
	msgbox DayCareRanch_Text_YouOnlyHaveOne, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_OnlyOneAliveMon:
	msgbox DayCareRanch_Text_WhatWillYouBattleWith, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_OnlyTwoAliveMons:
	msgbox DayCareRanch_Text_YoullBeLeftWithJustOne, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Withdraw a Pokemon
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_WithdrawMon:
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_eq VAR_RESULT, PARTY_SIZE, DayCareRanch_EventScript_PartyFull
	specialvar VAR_RESULT, RanchGetPenState
	setvar VAR_0x8004, 0
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, DayCareRanch_EventScript_CostPrompt
	@ Two mons — show level menu to pick which
	special ShowDaycareLevelMenu
	waitstate
	copyvar VAR_0x8004, VAR_RESULT
	goto_if_eq VAR_RESULT, DAYCARE_EXITED_LEVEL_MENU, DayCareRanch_EventScript_PenMenu
	goto DayCareRanch_EventScript_CostPrompt
	end

DayCareRanch_EventScript_CostPrompt:
	special GetDaycareCost
	goto_if_eq VAR_0x8005, 0, DayCareRanch_EventScript_FreeWithdraw
	msgbox DayCareRanch_Text_ItWillCostX, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, DayCareRanch_EventScript_CheckEnoughMoney
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_FreeWithdraw:
	msgbox DayCareRanch_Text_TakeBackFree, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, DayCareRanch_EventScript_DoFreeWithdraw
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_DoFreeWithdraw:
	specialvar VAR_RESULT, TakePokemonFromDaycare
	msgbox DayCareRanch_Text_HeresYourMon, MSGBOX_DEFAULT
	playmoncry VAR_RESULT, CRY_MODE_NORMAL
	msgbox DayCareRanch_Text_TookBackMon, MSGBOX_DEFAULT
	waitmoncry
	specialvar VAR_RESULT, RanchGetPenState
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, DayCareRanch_EventScript_AskWithdrawOther
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_CheckEnoughMoney:
	specialvar VAR_RESULT, IsEnoughForCostInVar0x8005
	goto_if_eq VAR_RESULT, 1, DayCareRanch_EventScript_DoWithdraw
	msgbox DayCareRanch_Text_NotEnoughMoney, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_DoWithdraw:
	specialvar VAR_RESULT, TakePokemonFromDaycare
	special SubtractMoneyFromVar0x8005
	playse SE_SHOP
	msgbox DayCareRanch_Text_HeresYourMon, MSGBOX_DEFAULT
	waitse
	playmoncry VAR_RESULT, CRY_MODE_NORMAL
	msgbox DayCareRanch_Text_TookBackMon, MSGBOX_DEFAULT
	waitmoncry
	@ Check if there's another to withdraw
	specialvar VAR_RESULT, RanchGetPenState
	goto_if_eq VAR_RESULT, DAYCARE_ONE_MON, DayCareRanch_EventScript_AskWithdrawOther
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_AskWithdrawOther:
	msgbox DayCareRanch_Text_TakeOtherBack, MSGBOX_YESNO
	goto_if_eq VAR_RESULT, YES, DayCareRanch_EventScript_WithdrawMon
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_PartyFull:
	msgbox DayCareRanch_Text_PartyFull, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Take Egg from pen
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_TakeEgg:
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_ne VAR_RESULT, PARTY_SIZE, DayCareRanch_EventScript_ReceiveEgg
	msgbox DayCareRanch_Text_PartyFullForEgg, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_ReceiveEgg:
	message DayCareRanch_Text_ReceivedEgg
	playfanfare MUS_LEVEL_UP
	waitfanfare
	waitbuttonpress
	msgbox DayCareRanch_Text_TakeGoodCare, MSGBOX_DEFAULT
	special GiveEggFromDaycare
	@ Clear the pending egg flag for this pen
	@ (GiveEggFromDaycare sets gRanchActiveSlot's flag)
	goto DayCareRanch_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Check Compatibility
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_CheckCompat:
	special SetDaycareCompatibilityString
	special ShowFieldMessageStringVar4
	waitmessage
	waitbuttonpress
	goto DayCareRanch_EventScript_PenMenu
	end

@ ──────────────────────────────────────────────
@ Collect All Eggs (from all pens)
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_CollectAllEggs:
	specialvar VAR_RESULT, RanchCountPendingEggs
	goto_if_eq VAR_RESULT, 0, DayCareRanch_EventScript_NoEggsWaiting
	special RanchCollectAllEggs
	msgbox DayCareRanch_Text_CollectedAllEggs, MSGBOX_DEFAULT
	goto DayCareRanch_MainMenu
	end

DayCareRanch_EventScript_NoEggsWaiting:
	msgbox DayCareRanch_Text_NoEggsWaiting, MSGBOX_DEFAULT
	goto DayCareRanch_MainMenu
	end

@ ──────────────────────────────────────────────
@ Check Status (summary of all pens)
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_CheckStatus:
	@ Iterate pens 0-7 and display a summary message
	@ Use a simple approach: check each pen and print status
	setvar VAR_0x8004, 0
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 1
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 2
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 3
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 4
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 5
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 6
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	setvar VAR_0x8004, 7
	special RanchSetActiveSlot
	specialvar VAR_RESULT, RanchGetPenState
	call DayCareRanch_EventScript_ShowPenStatus
	msgbox DayCareRanch_Text_StatusDone, MSGBOX_DEFAULT
	goto DayCareRanch_MainMenu
	end

DayCareRanch_EventScript_ShowPenStatus:
	switch VAR_RESULT
	case DAYCARE_EGG_WAITING, DayCareRanch_EventScript_PenStatusEgg
	case DAYCARE_TWO_MONS, DayCareRanch_EventScript_PenStatusTwo
	case DAYCARE_ONE_MON, DayCareRanch_EventScript_PenStatusOne
	@ Empty: skip
	return

DayCareRanch_EventScript_PenStatusEgg:
	special GetDaycareMonNicknames
	msgbox DayCareRanch_Text_StatusEgg, MSGBOX_DEFAULT
	return

DayCareRanch_EventScript_PenStatusTwo:
	special GetDaycareMonNicknames
	msgbox DayCareRanch_Text_StatusTwo, MSGBOX_DEFAULT
	return

DayCareRanch_EventScript_PenStatusOne:
	special GetDaycareMonNicknames
	msgbox DayCareRanch_Text_StatusOne, MSGBOX_DEFAULT
	return

@ ──────────────────────────────────────────────
@ Display levels gained helper
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_DisplayLevelsGained:
	specialvar VAR_RESULT, GetNumLevelsGainedFromDaycare
	call_if_ne VAR_RESULT, 0, DayCareRanch_EventScript_ShowLevelGain
	return

DayCareRanch_EventScript_ShowLevelGain:
	msgbox DayCareRanch_Text_GrownXLevels, MSGBOX_DEFAULT
	return

@ ──────────────────────────────────────────────
@ Pokemon Assistant (3rd mon slot)
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_AssistantMenu:
	special RanchGetAssistantInfo
	switch VAR_RESULT
	case 1, DayCareRanch_EventScript_AssistantEmpty
	case 2, DayCareRanch_EventScript_AssistantOccupied
	@ 0 = not available (shouldn't reach here)
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_AssistantEmpty:
	msgbox DayCareRanch_Text_AssistantSlotEmpty, MSGBOX_DEFAULT
	dynmultichoice 0, 0, FALSE, 3, 0, DYN_MULTICHOICE_CB_NONE, \
		DayCareRanch_Text_MenuDepositAssistant, \
		DayCareRanch_Text_MenuBack
	switch VAR_RESULT
	case 0, DayCareRanch_EventScript_DepositAssistant
	case 1, DayCareRanch_EventScript_PenMenu
	case MULTI_B_PRESSED, DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_AssistantOccupied:
	@ STR_VAR_1 has the assistant's nickname from RanchGetAssistantInfo
	msgbox DayCareRanch_Text_AssistantIs, MSGBOX_DEFAULT
	dynmultichoice 0, 0, FALSE, 4, 0, DYN_MULTICHOICE_CB_NONE, \
		DayCareRanch_Text_MenuWithdrawAssistant, \
		DayCareRanch_Text_MenuSwapAssistant, \
		DayCareRanch_Text_MenuBack
	switch VAR_RESULT
	case 0, DayCareRanch_EventScript_WithdrawAssistant
	case 1, DayCareRanch_EventScript_SwapAssistant
	case 2, DayCareRanch_EventScript_PenMenu
	case MULTI_B_PRESSED, DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_DepositAssistant:
	specialvar VAR_RESULT, CountPartyNonEggMons
	goto_if_eq VAR_RESULT, 1, DayCareRanch_EventScript_OnlyOneMon
	specialvar VAR_RESULT, CountPartyAliveNonEggMons
	goto_if_eq VAR_RESULT, 2, DayCareRanch_EventScript_OnlyTwoAliveMons
	msgbox DayCareRanch_Text_WhichMonAssistant, MSGBOX_DEFAULT
	fadescreen FADE_TO_BLACK
	special ChooseSendDaycareMon
	waitstate
	goto_if_eq VAR_0x8004, PARTY_NOTHING_CHOSEN, DayCareRanch_EventScript_PenMenu
	specialvar VAR_RESULT, CountPartyAliveNonEggMons_IgnoreVar0x8004Slot
	goto_if_eq VAR_RESULT, 0, DayCareRanch_EventScript_OnlyOneAliveMon
	special RanchStoreAssistant
	callnative UpdateFollowingPokemon
	waitse
	msgbox DayCareRanch_Text_AssistantDeposited, MSGBOX_DEFAULT
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_WithdrawAssistant:
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_eq VAR_RESULT, PARTY_SIZE, DayCareRanch_EventScript_PartyFull
	specialvar VAR_0x8005, RanchRemoveAssistant
	@ STR_VAR_1 has nickname, VAR_0x8005 has species
	waitse
	playmoncry VAR_0x8005, CRY_MODE_NORMAL
	msgbox DayCareRanch_Text_AssistantWithdrawn, MSGBOX_DEFAULT
	waitmoncry
	goto DayCareRanch_EventScript_PenMenu
	end

DayCareRanch_EventScript_SwapAssistant:
	@ First withdraw the current assistant
	specialvar VAR_RESULT, CalculatePlayerPartyCount
	goto_if_eq VAR_RESULT, PARTY_SIZE, DayCareRanch_EventScript_PartyFull
	specialvar VAR_0x8005, RanchRemoveAssistant
	msgbox DayCareRanch_Text_AssistantReturned, MSGBOX_DEFAULT
	@ Then deposit a new one
	goto DayCareRanch_EventScript_DepositAssistant
	end

@ ──────────────────────────────────────────────
@ Exit
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_Exit:
	msgbox DayCareRanch_Text_ComeAgain, MSGBOX_DEFAULT
	release
	end

@ ──────────────────────────────────────────────
@ Sign Event
@ ──────────────────────────────────────────────
DayCareRanch_EventScript_PokeblockSign::
	msgbox DayCareRanch_Text_PokeblockSign, MSGBOX_SIGN
	end

@ ==============================================
@ Strings — Menu
@ ==============================================
DayCareRanch_Text_WelcomeToRanch:
	.string "Welcome to LITTLEROOT RANCH!\p"
	.string "We care for your POKéMON across\n"
	.string "eight spacious breeding pens.\p"
	.string "How can I help you today?$"

DayCareRanch_Text_MenuManagePens:
	.string "Manage Pens$"

DayCareRanch_Text_MenuCollectEggs:
	.string "Collect Eggs$"

DayCareRanch_Text_MenuCheckStatus:
	.string "Check Status$"

DayCareRanch_Text_MenuExit:
	.string "Exit$"

DayCareRanch_Text_MenuDeposit:
	.string "Deposit POKéMON$"

DayCareRanch_Text_MenuWithdraw:
	.string "Withdraw POKéMON$"

DayCareRanch_Text_MenuCompatibility:
	.string "Check Compatibility$"

DayCareRanch_Text_MenuTakeEgg:
	.string "Take EGG$"

DayCareRanch_Text_MenuBack:
	.string "Back$"

DayCareRanch_Text_MenuAssistant:
	.string "POKéMON Assistant$"

DayCareRanch_Text_MenuDepositAssistant:
	.string "Place Assistant$"

DayCareRanch_Text_MenuWithdrawAssistant:
	.string "Take Back$"

DayCareRanch_Text_MenuSwapAssistant:
	.string "Swap Assistant$"

@ ==============================================
@ Strings — Pen Names
@ ==============================================
DayCareRanch_Text_Pen1:
	.string "Pen 1$"

DayCareRanch_Text_Pen2:
	.string "Pen 2$"

DayCareRanch_Text_Pen3:
	.string "Pen 3$"

DayCareRanch_Text_Pen4:
	.string "Pen 4$"

DayCareRanch_Text_Pen5:
	.string "Pen 5$"

DayCareRanch_Text_Pen6:
	.string "Pen 6$"

DayCareRanch_Text_Pen7:
	.string "Pen 7$"

DayCareRanch_Text_Pen8:
	.string "Pen 8$"

DayCareRanch_Text_WhichPen:
	.string "Which pen would you like to manage?$"

@ ==============================================
@ Strings — Pen Status Messages
@ ==============================================
DayCareRanch_Text_PenIsEmpty:
	.string "This pen is empty.\n"
	.string "Would you like to deposit a POKéMON?$"

DayCareRanch_Text_PenHasOneMon:
	.string "Your {STR_VAR_1} is doing well\n"
	.string "in this pen.$"

DayCareRanch_Text_PenHasTwoMons:
	.string "Your {STR_VAR_1} and {STR_VAR_2}\n"
	.string "are doing fine in this pen.$"

DayCareRanch_Text_EggWaiting:
	.string "Oh! An EGG was found in this pen!\p"
	.string "Your {STR_VAR_1} and {STR_VAR_2}\n"
	.string "had an EGG!$"

@ ==============================================
@ Strings — Deposit
@ ==============================================
DayCareRanch_Text_WhichMonToDeposit:
	.string "Which POKéMON should we look\n"
	.string "after?$"

DayCareRanch_Text_WellLookAfterYourMon:
	.string "We'll look after your {STR_VAR_1}\n"
	.string "for a while.\p"
	.string "Come back for it later.$"

DayCareRanch_Text_DepositAnother:
	.string "This pen can hold one more.\n"
	.string "Would you like to deposit another?$"

DayCareRanch_Text_YouOnlyHaveOne:
	.string "Oh? You only have one POKéMON.\n"
	.string "Come back another time.$"

DayCareRanch_Text_WhatWillYouBattleWith:
	.string "If you leave that POKéMON here,\n"
	.string "what will you battle with?\p"
	.string "Come back another time.$"

DayCareRanch_Text_YoullBeLeftWithJustOne:
	.string "If you leave that POKéMON here,\n"
	.string "you'll only have one left.\p"
	.string "You should catch some more first.$"

@ ==============================================
@ Strings — Withdraw
@ ==============================================
DayCareRanch_Text_ItWillCostX:
	.string "If you want your {STR_VAR_1} back,\n"
	.string "it will cost ¥{STR_VAR_2}.$"

DayCareRanch_Text_NotEnoughMoney:
	.string "You don't have enough money…$"

DayCareRanch_Text_HeresYourMon:
	.string "Here's your POKéMON!$"

DayCareRanch_Text_TookBackMon:
	.string "{PLAYER} took back {STR_VAR_1}\n"
	.string "from the RANCH.$"

DayCareRanch_Text_TakeOtherBack:
	.string "Take the other one back too?$"

DayCareRanch_Text_PartyFull:
	.string "Your team is full.\n"
	.string "Make some room first.$"

DayCareRanch_Text_TakeBackFree:
	.string "Your {STR_VAR_1} hasn't grown\n"
	.string "any levels. Take it back?$"

@ ==============================================
@ Strings — Egg
@ ==============================================
DayCareRanch_Text_ReceivedEgg:
	.string "{PLAYER} received the EGG\n"
	.string "from the RANCH.$"

DayCareRanch_Text_TakeGoodCare:
	.string "Take good care of it!$"

DayCareRanch_Text_PartyFullForEgg:
	.string "You have no room for the EGG…\n"
	.string "Come back when you've made room.$"

DayCareRanch_Text_CollectedAllEggs:
	.string "All ready EGGs have been\n"
	.string "collected. Take good care!$"

DayCareRanch_Text_NoEggsWaiting:
	.string "There are no EGGs waiting\n"
	.string "at the moment.$"

@ ==============================================
@ Strings — Compatibility / Levels
@ ==============================================
DayCareRanch_Text_GrownXLevels:
	.string "Your {STR_VAR_1} has grown\n"
	.string "by {STR_VAR_2} levels.$"

@ ==============================================
@ Strings — Check Status
@ ==============================================
DayCareRanch_Text_StatusEgg:
	.string "Pen {STR_VAR_3}: {STR_VAR_1} & {STR_VAR_2}\n"
	.string "- EGG waiting!$"

DayCareRanch_Text_StatusTwo:
	.string "Pen {STR_VAR_3}: {STR_VAR_1} & {STR_VAR_2}$"

DayCareRanch_Text_StatusOne:
	.string "Pen {STR_VAR_3}: {STR_VAR_1}$"

DayCareRanch_Text_StatusDone:
	.string "That's all for now.$"

@ ==============================================
@ Strings — Assistant
@ ==============================================
DayCareRanch_Text_AssistantSlotEmpty:
	.string "This pen's POKéMON ASSISTANT\n"
	.string "slot is empty.\p"
	.string "An assistant helps genderless\n"
	.string "POKéMON produce mutations.$"

DayCareRanch_Text_AssistantIs:
	.string "This pen's assistant is\n"
	.string "{STR_VAR_1}.$"

DayCareRanch_Text_WhichMonAssistant:
	.string "Which POKéMON should be the\n"
	.string "assistant?$"

DayCareRanch_Text_AssistantDeposited:
	.string "{STR_VAR_1} was placed as the\n"
	.string "pen's assistant.$"

DayCareRanch_Text_AssistantWithdrawn:
	.string "Took back {STR_VAR_1} from\n"
	.string "the assistant slot.$"

DayCareRanch_Text_AssistantReturned:
	.string "{STR_VAR_1} was returned\n"
	.string "to you.$"

@ ==============================================
@ Strings — General
@ ==============================================
DayCareRanch_Text_ComeAgain:
	.string "Come see us again!$"

DayCareRanch_Text_PokeblockSign:
	.string "LITTLEROOT RANCH\n"
	.string ""Where your POKéMON are family."$"
