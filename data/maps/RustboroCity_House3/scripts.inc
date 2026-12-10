RustboroCity_House3_MapScripts::
	.byte 0

RustboroCity_House3_EventScript_OldMan::
	generic_npc_talk 16384 @ house

RustboroCity_House3_EventScript_OldWoman::
	generic_npc_talk 16384 @ house

RustboroCity_House3_EventScript_Pekachu::
	lock
	faceplayer
	waitse
	playmoncry SPECIES_PIKACHU, CRY_MODE_NORMAL
	msgbox RustboroCity_House3_Text_Pekachu, MSGBOX_DEFAULT
	waitmoncry
	release
	end

RustboroCity_House3_Text_Pekachu:
	.string "PEKACHU: Peka!$"

