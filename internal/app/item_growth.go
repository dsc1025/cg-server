package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func itemNotice(message string) string {
	return "zdr -1 " + protocol.Escape("P|"+prepared(message, 255)) + " 4 0 \n"
}

func (s *server) useFame(p *link, v *player, view inventoryView, slot int) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		maximum := s.cfg.primary.Integer("maxfame", 200999)
		if maximum < 0 {
			maximum = 200999
		}
		item := l.Items[slot]
		amount := int32(s.itemRoll(int(item.Fields[46]), int(item.Fields[47])))
		if amount > maximum {
			amount = 0
		}
		l.State.Fame = min(maximum, l.State.Fame+amount)
		l.ConsumeItem(slot)
		return view.slots(v.inventoryPage, slot) + textPacket("Zd", fmt.Sprintf(s.cfg.messages[544], amount)), true
	})
}

func (s *server) useSkillExperience(p *link, v *player, view inventoryView, slot int) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		d := s.cfg.data
		text := l.Items[slot].Text[3]
		if !l.Items[slot].ArgumentValid() {
			return "", false
		}
		maximum := min(30, s.cfg.primary.Integer("maxskilllevel", 10))
		if maximum < 0 {
			maximum = 10
		}
		index, known, err := l.SkillItemSlot(d.Skills, maximum, s.itemRoll)
		if err != nil {
			return "", false
		}
		if !known {
			return "", true
		}
		if index < 0 {
			return textPacket("Zd", s.cfg.messages[1068]), true
		}
		var amount int32
		if len(text) > 2 {
			amount = itemNumber(text[2:])
		}
		skill := &l.Skills[index]
		name := d.Skills.Skills[d.Skills.SkillIndex[skill.ID]].Name
		gain, ok := l.AddSkillExperience(index, amount, d.Skills)
		if !ok {
			return "", false
		}
		var out string
		if gain.LevelChanged {
			if l.Recalculate(d, s.cfg.primary) != nil {
				return "", false
			}
			out = maskedNumbers("aPc", 0x200000, l.Status.Modifiers[2]) + maskedNumbers("UU", 0x800, l.State.DuelPoint)
			capacity := min(30, int(s.cfg.primary.Integer("maxtechlevel", 11)))
			if capacity < 0 {
				capacity = 11
			}
			l.RefreshTechs(index, d.Skills, capacity)
			tech, err := techPackets(l, d, capacity, p.login.kind, s.cfg.messages, skill.ID)
			if err != nil {
				return "", false
			}
			out += tech
		}
		if gain.Changed {
			packet, err := skillRange(l, d.Skills, index, index+1)
			if err != nil {
				return "", false
			}
			out += packet
		}
		out += textPacket("Zd", fmt.Sprintf(s.cfg.messages[2088], name, amount))
		if gain.LevelChanged {
			out += textPacket("Zd", fmt.Sprintf(s.cfg.messages[2089], name))
		}
		mask, values := workBonuses(l, gain)
		out += maskedNumbers("aPc", mask, values...)
		if mask != 0 {
			out += maskedNumbers("aPc", mask, values...)
		}
		l.ConsumeItem(slot)
		return out + view.slots(v.inventoryPage, slot), true
	})
}

func (s *server) useAttributes(p *link, v *player, view inventoryView, slot int, petMode bool) (outcome, []byte) {
	return s.commitItem(p, v, func(l *character.Login) (string, bool) {
		var changes [5]int32
		text := l.Items[slot].Text[3]
		if !l.Items[slot].ArgumentValid() {
			return "", false
		}
		if n, _ := fmt.Sscanf(text, "%d,%d,%d,%d,%d", &changes[0], &changes[1], &changes[2], &changes[3], &changes[4]); n != 5 {
			return "", true
		}
		var pet *character.Pet
		petSlot := -1
		if petMode {
			for i := range 5 {
				if candidate := l.Pets[i]; candidate != nil && candidate.Fields[56] == 0 && candidate.Fields[70] == 2 {
					pet, petSlot = candidate, i
					break
				}
			}
			if pet == nil {
				return itemNotice(s.cfg.messages[2090]), true
			}
		}
		switch l.AdjustPoints(pet, changes) {
		case 2:
			return itemNotice(s.cfg.messages[1050]), true
		case 3:
			return itemNotice(s.cfg.messages[1051]), true
		}
		maximum := max(1, int(s.cfg.primary.Integer("maxlevel", 130)))
		var out string
		var err error
		if petMode {
			if l.RecalculatePet(petSlot, s.cfg.data, s.cfg.primary) != nil {
				return "", false
			}
			out, err = petStatus(l, petSlot, s.cfg.data, maximum)
			out = Numbers("sA", int32(petSlot), pet.Fields[42]) + out
		} else {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return "", false
			}
			out, err = CharacterStatus(l, s.cfg.data, maximum, false)
		}
		if err != nil {
			return "", false
		}
		l.Items[slot] = nil
		out += view.slots(v.inventoryPage, slot)
		if petMode {
			out += itemNotice(fmt.Sprintf(s.cfg.messages[2091], pet.Text[0]))
		}
		for i, id := range [...]int32{1054, 1052, 1056, 1058, 1060} {
			n := changes[i]
			if n == 0 {
				continue
			}
			if n < 0 {
				id, n = id+1, -n
			}
			out += itemNotice(fmt.Sprintf(s.cfg.messages[id], n))
		}
		return out, true
	})
}

func (s *server) useImage(p *link, v *player, view inventoryView, slot int, transform bool) (outcome, []byte) {
	var notice string
	result, reply := s.commitItem(p, v, func(l *character.Login) (string, bool) {
		image := int32(0x18a24)
		var name, out string
		if transform {
			text := l.Items[slot].Text[3]
			if !l.Items[slot].ArgumentValid() {
				return "", false
			}
			if n, _ := fmt.Sscanf(text, "%d:%31s", &image, &name); n != 2 {
				return "", true
			}
			l.ConsumeItem(slot)
			out = view.slots(v.inventoryPage, slot)
		}
		l.State.BaseImageNumber, l.State.BaseBaseImageNumber = image, image
		if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return "", false
		}
		record, err := s.playerRecord(v)
		if err != nil {
			return "", false
		}
		notice = textPacket("nsY", record)
		out += notice
		if transform {
			out += itemNotice(fmt.Sprintf(s.cfg.messages[1354], shortField(name, 31)))
		} else {
			l.ConsumeItem(slot)
			out += view.slots(v.inventoryPage, slot)
		}
		return out, true
	})
	if result == handled && notice != "" {
		s.nearbyPacket(p.recipient, p, notice)
	}
	return result, reply
}
