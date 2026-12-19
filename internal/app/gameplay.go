package app

func (s *server) registerGameplay() {
	s.itemEncounter = s.startItemEncounter
	s.route.handlers["warp_event"] = s.receiveWarp
	s.route.handlers["house_event"] = s.receiveHouseEvent
	s.route.handlers["growth"] = s.receiveGrowth
	s.route.handlers["own_title"] = s.receiveTitle
	s.route.handlers["title"] = s.receiveTitle
	s.route.handlers["position"] = s.receivePosition
	s.route.handlers["skill_order"] = s.receiveSkillOrder
	s.route.handlers["pet_skill_order"] = s.receiveSkillOrder
	s.route.handlers["inventory"] = s.receiveInventory
	s.route.handlers["pet_name"] = s.receivePetName
	s.route.handlers["pet_swap"] = s.receivePetSwap
	s.route.handlers["pet_states"] = s.receivePetStates
	s.route.handlers["pet_equipment"] = s.receivePetEquipment
	s.route.handlers["bank_page"] = s.receiveBankPage
	s.route.handlers["bank_window"] = s.receiveBankWindow
	s.route.handlers["npc_window"] = s.receiveNPCWindow
	s.route.handlers["party"] = s.receiveParty
	s.route.handlers["party_window"] = s.receiveParty
	s.route.handlers["addressbook_exchange"] = s.receiveAddressBook
	s.route.handlers["guild_roster"] = s.receiveGuildRoster
	s.route.handlers["guild_dissolution"] = s.receiveGuildDissolution
	for _, name := range []string{"guild_remove", "guild_leave", "guild_member_title", "guild_title", "guild_metadata"} {
		s.route.handlers[name] = s.receiveGuildChange
	}
	s.route.handlers["guild_invite"] = s.receiveGuildInvite
	s.route.handlers["guild_window"] = s.receiveGuildInvite
	s.route.handlers["addressbook_remove"] = s.receiveAddressBook
	s.route.handlers["item_targets"] = s.receiveItemTargets
	s.route.handlers["character_parameter"] = s.receiveParameter
	s.route.handlers["skill"] = s.receiveSkill
	s.route.handlers["recipe_list"] = s.receiveRecipes
	s.route.handlers["item_stamp"] = s.receiveItemStamp
	s.route.handlers["item_activation"] = s.receiveItem
	s.route.handlers["item_use"] = s.receiveItem
	s.route.handlers["trade_targets"] = s.receiveTrade
	for _, key := range []string{"stall_start", "stall_browse", "stall_end", "stall_purchase"} {
		s.route.handlers[key] = s.receiveStall
	}
	s.route.handlers["chat"] = s.receiveChat
	s.route.handlers["battle_command"] = s.receiveBattleCommand
	s.route.handlers["login_gate"] = s.receiveLoginGate
	s.route.handlers["watch_start"] = s.receiveBattleMenu
	s.route.handlers["watch_window"] = s.receiveBattleMenu
	s.route.handlers["mail"] = s.receiveMail
	s.route.handlers["pet_mail"] = s.receivePetMail
	s.route.handlers["profile_mail"] = s.receiveProfileMail
	s.route.handlers["profile_window"] = s.receiveProfileWindow
	s.route.handlers["shovel_window"] = s.receiveShovelWindow
	s.route.handlers["profile_query"] = s.receiveProfileQuery
	for _, name := range []string{"profile_contact_remove", "profile_visibility", "profile_update", "profile_categories", "profile_detail"} {
		s.route.handlers[name] = s.receiveProfile
	}
	for _, name := range []string{"item_drop", "pet_drop", "gold_drop", "pickup"} {
		s.route.handlers[name] = s.receiveGround
	}
	s.route.handlers["walk"] = s.receiveWalk
	s.route.handlers["client_flags"] = s.clientFlags
	s.route.handlers["map"] = s.mapRequest
}
