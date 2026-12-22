package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

func (s *server) expireInventory(p *link, v *player, now int32) {
	limit := min(len(v.login.Items), int(v.login.State.ItemLimit))
	var expired []int
	for slot := 0; slot < limit; slot++ {
		item := v.login.Items[slot]
		if item != nil && itemExpired(item, now) {
			expired = append(expired, slot)
		}
	}
	if len(expired) == 0 {
		return
	}
	var out string
	if s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		view := inventoryView{s.cfg, l, now}
		for _, slot := range expired {
			out += textPacket("Zd", fmt.Sprintf(s.cfg.messages[557], l.Items[slot].Text[1]))
			l.Items[slot] = nil
			out += view.slots(v.inventoryPage, slot)
		}
		if expired[0] < 8 {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			out += equipmentStatus(l)
		}
		return true
	}) {
		if v.walk.riding && v.login.RidingLevel() < 1 {
			out += s.dismount(p, v)
		}
		s.sendSelection(p, []byte(out))
		if p.entry.Closing {
			s.inventoryErr = fmt.Errorf("inventory expiry notification failed for session %d", p.entry.ID.Serial)
		}
	}
}

type fieldUse uint8

const (
	fieldUseUnknown fieldUse = iota
	fieldUseKey
	fieldUseBombAttack
	fieldUseMasterKey
	fieldUseMap
	fieldUseIncense
	fieldUseShovel
	fieldUseWarp
	fieldUseExchange
	fieldUseProfile
	fieldUseShowWindow
	fieldUseLotteryGold
	fieldUseLotteryPet
	fieldUseLotteryItem
	fieldUseSkillExperience
	fieldUseFame
	fieldUseAttributes
	fieldUseImage
	fieldUseMystery
	fieldUsePeriodic
	fieldUseRecovery
	fieldUseCard
	fieldUsePassive
)

func fieldUseFor(handler string) fieldUse {
	switch handler {
	case "ITEMBOX_useKey", "IBuK":
		return fieldUseKey
	case "IuBA":
		return fieldUseBombAttack
	case "ITEM_useMasterKey", "IuMK":
		return fieldUseMasterKey
	case "ITEM_useMap", "IuMp":
		return fieldUseMap
	case "ITEM_useTohelos", "IuTh", "ITEM_useInverseTohelos", "IuIT", "ITEM_useCashTohelos", "ITEM_useCashInTohelos":
		return fieldUseIncense
	case "ITEM_useShovel", "IuSh":
		return fieldUseShovel
	case "ITEM_useWarp", "IuWr":
		return fieldUseWarp
	case "ChangeItem", "ChIt":
		return fieldUseExchange
	case "ITEM_useProfileCard", "IuPC":
		return fieldUseProfile
	case "UseShowWindow", "USWn":
		return fieldUseShowWindow
	case "ITEM_useLotteryGold", "IuLG":
		return fieldUseLotteryGold
	case "ITEM_useLotteryPet", "IuLP":
		return fieldUseLotteryPet
	case "ITEM_useLotteryItem", "IuLI":
		return fieldUseLotteryItem
	case "ITEM_useSkillExpUp", "IuSE":
		return fieldUseSkillExperience
	case "ITEM_useFame", "IuFA":
		return fieldUseFame
	case "ITEM_useChangeStatus", "IuCS", "ITEM_useChangePetStatus", "IuCP":
		return fieldUseAttributes
	case "ITEM_useChangeImage", "ITEM_useMetamorphosis", "IuCM":
		return fieldUseImage
	case "ITEM_useMystery", "IuMs":
		return fieldUseMystery
	case "IuPE":
		return fieldUsePeriodic
	case "ITEM_useRecovery", "IuRc":
		return fieldUseRecovery
	case "ITEM_useTimecard", "IuFT", "ITEM_useResetStatus", "IuCA":
		return fieldUseCard
	case "ITEM_useSeal", "IuSl", "ITEM_useMagicAttack", "IuMA", "ITEM_useBomb", "IuBb", "ITEM_guildmon", "IuGM", "ITEMBOX_usefunc", "IBuf":
		return fieldUsePassive
	}
	return fieldUseUnknown
}

func (action fieldUse) configured(item *character.Item) bool {
	switch action {
	case fieldUseUnknown, fieldUsePassive, fieldUseMystery:
		return false
	case fieldUseKey:
		return item.Fields[3] == 28 && item.ArgumentValid()
	case fieldUseMasterKey:
		return item.Fields[70] > 0 && item.ArgumentValid()
	case fieldUseIncense:
		return validIncense(item, inverseIncense(item.Text[7]))
	case fieldUsePeriodic:
		return item.Fields[45] == 22
	case fieldUseRecovery:
		return item.RecoveryMode() >= 0
	case fieldUseWarp:
		return item.ArgumentValid() && strings.Count(item.Text[3], "|") >= 3
	case fieldUseExchange:
		if !item.ArgumentValid() {
			return false
		}
		_, _, ok := exchangeChoices(item.Text[3])
		return ok
	case fieldUseSkillExperience, fieldUseAttributes:
		return item.ArgumentValid()
	case fieldUseImage:
		return item.Text[7] == "ITEM_useChangeImage" || item.ArgumentValid()
	}
	return true
}

func inverseIncense(handler string) bool {
	return handler == "ITEM_useInverseTohelos" || handler == "IuIT" || handler == "ITEM_useCashInTohelos"
}

func validIncense(item *character.Item, inverse bool) bool {
	return inverse && item.Fields[45] == 8 || !inverse && item.Fields[45] == 7
}

func itemExpired(item *character.Item, now int32) bool {
	return item.Fields[68] == 1 && item.Fields[69] < now
}

func fieldItemAvailable(item *character.Item, now int32) bool {
	return item.Fields[6]&1 != 0 && !itemExpired(item, now)
}

func (s *server) receiveItem(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle {
		return handled, nil
	}
	field := func(n int) int32 { return protocol.Integer(protocol.Field(q.fields, n)) }
	s.verifyWalk(p, v, field(1), field(2))
	now := int32(q.now.Unix())
	s.expireInventory(p, v, now)
	l := &v.login
	slot, index := int(field(3)), int(field(4))
	if slot > 7 {
		slot += 20 * v.inventoryPage
	}
	if slot < 0 || slot >= min(len(l.Items), int(l.State.ItemLimit)) || l.State.DataFlags1&1 != 0 {
		return handled, nil
	}
	item := l.Items[slot]
	if item == nil || !fieldItemAvailable(item, now) {
		return handled, nil
	}
	view := inventoryView{s.cfg, l, now}
	handler := item.Text[7]
	action := fieldUseFor(handler)
	if q.fields[0] == "iVfo" {
		if slot < 8 || index < 0 || index >= len(v.targets) || item.Fields[63] == 0 || v.targetItem != nil && v.targetItem != item || action != fieldUseRecovery {
			return handled, nil
		}
		ref := v.targets[index]
		if !item.ArgumentValid() {
			return failed, nil
		}
		if item.RecoveryMode() < 1 {
			return handled, nil
		}
		if ref.ground != (game.Handle[game.Object]{}) {
			if item.RecoveryMode() != 1 || s.frontPet(p, v, ref) == nil {
				return handled, nil
			}
			return s.recoverGroundPet(p, v, view, slot, ref)
		}
		target, t, pet := s.resolveTarget(p, v, ref)
		if t == nil {
			return handled, nil
		}
		return s.useRecovery(p, v, view, slot, target, t, pet, false)
	}
	target, t, pet := p, v, -1
	switch {
	case index < 0 || index > 37:
		return handled, nil
	case index >= 11:
		target, t = nil, nil
	case index >= 6:
		party := s.partyIDs(p, v)
		if index-6 >= len(party) {
			return handled, nil
		}
		target, t, pet = s.resolveTarget(p, v, itemTarget{id: party[index-6], scene: p.recipient.Scene})
		if t == nil {
			return handled, nil
		}
	case index > 0:
		pet = index - 1
		if l.Pets[pet] == nil {
			return handled, nil
		}
	}
	if dest := int(item.Category()); dest >= 0 {
		if len(l.Items) < 8 {
			return handled, nil
		}
		if dest == 2 && l.Items[2] != nil {
			dest = 3
		} else if dest == 5 && l.Items[5] != nil && l.Items[5].Fields[3] != item.Fields[3] && (l.Items[6] == nil || l.Items[6].Fields[3] == item.Fields[3]) {
			dest = 6
		}
		return s.moveInventory(p, v, view, slot, dest, -1, false)
	}
	if item.Fields[63] == 0 {
		return handled, []byte(textPacket("Zd", s.cfg.messages[524]))
	}
	switch action {
	case fieldUseKey:
		return s.useKey(p, v, q.now, slot)
	case fieldUseBombAttack:
		if s.itemEncounter == nil {
			return failed, nil
		}
		s.bombAttack(p, v, item, q.now)
	case fieldUseMasterKey:
		return s.masterKey(p, v, view, slot)
	case fieldUseMap:
		return s.useMap(p, v, view, slot)
	case fieldUseIncense:
		inverse := inverseIncense(handler)
		return s.useIncense(p, v, view, slot, inverse, handler == "ITEM_useCashTohelos" || handler == "ITEM_useCashInTohelos")
	case fieldUseShovel:
		return s.useShovel(p, v, slot, q.now)
	case fieldUseWarp:
		return s.useWarpItem(p, v, view, slot, q.now)
	case fieldUseExchange:
		return s.exchangeItem(p, v, view, slot)
	case fieldUseProfile:
		return s.openProfileCard(p, v, item)
	case fieldUseShowWindow:
		return s.commitItem(p, v, func(l *character.Login) (string, bool) {
			item.Text[3] = l.State.CDKey
			item.Fields[70], item.Fields[71], item.Fields[72] = l.State.Registration, 7, item.Fields[1]
			return "", true
		})
	case fieldUseLotteryGold:
		return s.useLottery(p, v, view, slot, 0)
	case fieldUseLotteryPet:
		return s.useLottery(p, v, view, slot, 1)
	case fieldUseLotteryItem:
		return s.useLottery(p, v, view, slot, 2)
	case fieldUseSkillExperience:
		return s.useSkillExperience(p, v, view, slot)
	case fieldUseFame:
		return s.useFame(p, v, view, slot)
	case fieldUseAttributes:
		return s.useAttributes(p, v, view, slot, handler == "IuCP" || handler == "ITEM_useChangePetStatus")
	case fieldUseImage:
		return s.useImage(p, v, view, slot, handler != "ITEM_useChangeImage")
	case fieldUseMystery:
		return failed, nil
	case fieldUsePeriodic:
		return s.enablePeriodic(p, v, slot)
	case fieldUseRecovery:
		if !item.ArgumentValid() {
			return failed, nil
		}
		mode := item.RecoveryMode()
		if mode > 0 {
			previous, source := v.targets, v.targetItem
			out := s.itemTargets(p, v, mode, -1)
			v.targetItem = item
			result, reply := s.commitItem(p, v, func(*character.Login) (string, bool) { return out, true })
			if result != handled {
				v.targets, v.targetItem = previous, source
			}
			return result, reply
		} else if mode == 0 && t != nil {
			return s.useRecovery(p, v, view, slot, target, t, pet, true)
		}
	case fieldUseCard:
		return s.useCard(p, v, view, slot, handler == "IuFT" || handler == "ITEM_useTimecard")
	case fieldUsePassive:
	default:
		return handled, []byte(textPacket("Zd", s.cfg.messages[523]))
	}
	return s.commitItem(p, v, func(*character.Login) (string, bool) { return "", true })
}

func (s *server) itemTitles(l *character.Login) (string, bool) {
	return s.eventTitles(l, 1)
}

func (s *server) eventTitles(l *character.Login, event int) (string, bool) {
	added, removed, valid := l.UpdateTitles(&s.cfg.data.Growth, event)
	if !valid || added+removed == 0 {
		return "", valid
	}
	packet, err := titlePacket(l, s.cfg.data)
	return s.titleChanges(removed, added) + packet, err == nil
}

func (s *server) commitItem(p *link, v *player, apply func(*character.Login) (string, bool)) (outcome, []byte) {
	var out string
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		result, ok := apply(l)
		if !ok {
			return false
		}
		titles, ok := s.itemTitles(l)
		out = result + titles
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return ok && err == nil
	}) {
		return failed, nil
	}
	return handled, []byte(out)
}

func (s *server) useCard(p *link, v *player, view inventoryView, slot int, timecard bool) (outcome, []byte) {
	timers := v.timers
	result, reply := s.commitItem(p, v, func(l *character.Login) (string, bool) {
		a := &l.State
		if !timecard {
			if !a.ResetPoints() || l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return "", false
			}
			out, err := CharacterStatus(l, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))), false)
			l.ConsumeItem(slot)
			out += Numbers("kg", a.LevelUpPoint) + view.slots(v.inventoryPage, slot)
			return out + "zdr -1 " + protocol.Escape("P|"+prepared(s.cfg.messages[543], 127)) + " 4 0 \n", err == nil
		}
		previous := timers.Fever
		if timers.Active(a, view.now, false) {
			timers.Stop(a, view.now)
			return textPacket("Zd", s.cfg.messages[1067]) + Numbers("MTg", a.FeverHaveTime, 0), true
		}
		var out string
		if previous != 0 {
			out = Numbers("MTg", a.FeverHaveTime, 0)
		}
		item := l.Items[slot]
		item.Fields[65]--
		if item.Fields[65] < 1 {
			l.Items[slot] = nil
		}
		out += view.slots(v.inventoryPage, slot) + textPacket("Zd", s.cfg.messages[1066])
		remaining := a.FeverHaveTime
		if timers.Active(a, view.now, true) {
			out += Numbers("MTg", a.FeverHaveTime, 1)
		} else if remaining > 0 {
			if view.now+min(remaining, timers.MaxHours*3600) != 0 {
				out += Numbers("MTg", a.FeverHaveTime, 0)
			}
			out += Numbers("MTg", a.FeverHaveTime, 0)
		}
		return out, true
	})
	if result == handled {
		v.timers = timers
		v.walk.extraCost = timers.Fever > view.now
	}
	return result, reply
}
