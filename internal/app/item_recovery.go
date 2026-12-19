package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) recoveryMessages(v, t *player, name string, effect character.Recovery, actual [7]int32) (string, string) {
	ids := [4][7]int32{
		{1027, 1028, 1029, 1030, 1070, -1, 1071},
		{1032, 1033, 1034, 1035, 1072, -1, 1073},
		{1037, 1038, 1039, 1040, 1074, -1, 1075},
		{1042, 1043, 1044, 1045, 1076, -1, 1077},
	}
	var owner, recipient string
	for i, n := range actual {
		if effect.Mask&(1<<i) == 0 || i == 5 {
			continue
		}
		row := 0
		if effect.Values[i] < 0 {
			row, n = 1, -n
		}
		owner += textPacket("Zd", fmt.Sprintf(s.cfg.messages[ids[row][i]], name, n))
		if t != v && effect.Mask&8 == 0 {
			recipient += textPacket("Zd", fmt.Sprintf(s.cfg.messages[ids[row+2][i]], v.login.State.Name, name, n))
		}
	}
	return owner, recipient
}

func (s *server) recoverGroundPet(p *link, v *player, view inventoryView, slot int, ref itemTarget) (outcome, []byte) {
	l := &v.login
	item := l.Items[slot]
	var out, notice string
	var reason int32
	ok := s.world.EditGroundPet(v.presence, l, ref.ground, func(recipient *character.Login, pet *character.Pet, eat *int32) bool {
		food := item.Fields[45] == 5
		if food && *eat > 0 && view.now <= *eat {
			reason = 1047
			return false
		}
		var effect character.Recovery
		effect, reason = item.RecoveryValues(pet, l.State.CDKey, s.itemRoll)
		if reason != 0 || effect.Mask == 0 {
			return false
		}
		var actual [7]int32
		actual, reason = recipient.ApplyRecovery(pet, effect)
		if reason != 0 {
			return false
		}
		if food {
			pet.Fields[46], *eat = 0, view.now+item.Fields[46]
		}
		name := pet.Text[1]
		if name == "" {
			name = pet.Text[0]
		}
		msg, _ := s.recoveryMessages(v, v, name, effect, actual)
		notice = v.injuryNotice()
		l.ConsumeItem(slot)
		out = notice + msg + view.slots(v.inventoryPage, slot)
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	})
	if !ok {
		if reason > 0 {
			return handled, []byte(textPacket("Zd", s.cfg.messages[reason]))
		}
		return handled, nil
	}
	v.targets, v.targetItem = nil, nil
	s.nearbyPacket(p.recipient, p, notice)
	return handled, []byte(out)
}

func (s *server) useRecovery(p *link, v *player, view inventoryView, slot int, target *link, t *player, petSlot int, direct bool) (outcome, []byte) {
	item := v.login.Items[slot]
	deadline := &t.timers.Eat
	name := t.login.State.Name
	var pet *character.Pet
	if petSlot >= 0 {
		pet = t.login.Pets[petSlot]
		if pet == nil || pet.Fields[56] != 0 {
			return handled, nil
		}
		deadline = &t.petEat[petSlot]
		name = pet.Text[1]
		if name == "" {
			name = pet.Text[0]
		}
	}
	food := item.Fields[45] == 5
	if food && *deadline > 0 && view.now <= *deadline {
		return handled, []byte(textPacket("Zd", s.cfg.messages[1047]))
	}
	effect, reason := item.RecoveryValues(pet, v.login.State.CDKey, s.itemRoll)
	if reason > 0 {
		return handled, []byte(textPacket("Zd", s.cfg.messages[reason]))
	}
	if effect.Mask == 0 || reason < 0 {
		return handled, nil
	}
	var out, other, ownerNotice, targetNotice string
	apply := func(l, recipient *character.Login) bool {
		var actual [7]int32
		actual, reason = recipient.ApplyRecovery(pet, effect)
		if reason != 0 || recipient.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		if food {
			if pet == nil {
				recipient.State.EatTime = 0
			} else {
				pet.Fields[46] = 0
			}
		}
		if pet == nil {
			status, err := characterSummary(recipient, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))), false)
			if err != nil {
				return false
			}
			other = maskedNumbers("UU", 0x4000, recipient.State.Penalty) + status
			if target != p {
				targetNotice = t.injuryNotice()
				other += targetNotice + other
			}
		} else {
			other = maskedNumbers("IsSy "+protocol.Number(int32(petSlot)), 0x2008028, pet.Fields[9], pet.Fields[10], pet.Loyalty, pet.Fields[38])
		}
		if target == p {
			out, other = other, ""
		}
		ownerNotice = v.injuryNotice()
		ownerMsg, recipientMsg := s.recoveryMessages(v, t, name, effect, actual)
		l.ConsumeItem(slot)
		out += ownerNotice + ownerMsg + view.slots(v.inventoryPage, slot)
		other += recipientMsg
		if direct {
			titles, valid := s.itemTitles(l)
			if !valid {
				return false
			}
			out += titles
		}
		preview := p.stream
		if _, err := preview.Encode([]byte(out), s.dict, false); err != nil {
			return false
		}
		if other != "" {
			preview = target.stream
			if _, err := preview.Encode([]byte(other), s.dict, false); err != nil {
				return false
			}
		}
		return true
	}
	var ok bool
	if v == t {
		ok = s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool { return apply(l, l) })
	} else {
		ok = s.world.EditPair(v.presence, &v.login, t.presence, &t.login, apply)
	}
	if !ok {
		if reason > 0 {
			return handled, []byte(textPacket("Zd", s.cfg.messages[reason]))
		}
		return handled, nil
	}
	v.targets, v.targetItem = nil, nil
	if food {
		*deadline = view.now + item.Fields[46]
	}
	if targetNotice != "" {
		s.nearbyPacket(target.recipient, target, targetNotice)
	}
	s.nearbyPacket(p.recipient, p, ownerNotice)
	if other != "" {
		s.sendSelection(target, []byte(other))
	}
	return handled, []byte(out)
}
