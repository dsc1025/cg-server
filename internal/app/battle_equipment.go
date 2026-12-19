package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) exitEquipment(h battleHandle, b *game.BattleRuntime, e *game.BattleEntry) {
	if b.Type == 3 {
		return
	}
	p, v := s.battlePlayer(h, e)
	if v == nil || p.entry.Closing {
		return
	}
	l := &v.login
	view := inventoryView{s.cfg, l, max(b.Created, b.Now)}
	for slot, item := range l.Items[:min(8, len(l.Items))] {
		if item != nil && item.Fields[65] < item.Fields[71] {
			if packet := view.slots(v.inventoryPage, slot); packet != "" {
				s.sendSelection(p, []byte(packet))
			}
		}
	}
	petSlot := int(l.State.DefaultPet)
	pet := l.Pets[petSlot]
	if pet == nil || petSlot < 0 || petSlot >= 5 {
		return
	}
	present := e.Actor.Mount != nil && e.Actor.Mount.Pet == pet
	for i := 5; i < 10; i++ {
		a := &b.Roster[e.Fields[1]][i].Actor
		if a.Pet == pet && a.Owner == e.Actor.Number {
			present = true
			break
		}
	}
	if !present {
		return
	}
	for slot, item := range pet.Equipment {
		if item != nil && item.Fields[65] < item.Fields[71] {
			if record, err := view.petRecord(pet, slot); err == nil {
				s.sendSelection(p, []byte(textPacket("iKe "+protocol.Number(int32(petSlot)), record)))
			}
		}
	}
}

func (s *server) battleEquipmentChange(p *link, v *player, petSlot, slot int, now int32) bool {
	var packet string
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		view := inventoryView{s.cfg, l, now}
		if petSlot < 0 {
			if slot < 0 || slot >= len(l.Items) || l.Items[slot] == nil {
				return false
			}
			item := l.Items[slot]
			if slot >= 8 {
				doll := item.Fields[45] == 15 && (item.Fields[46] == 1 || item.Fields[46] == 2)
				magic := item.Text[7] == "ITEM_useMagicAttack" || item.Text[7] == "IuMA"
				recovery := item.Text[7] == "ITEM_useRecovery" || item.Text[7] == "IuRc"
				bomb := item.Fields[3] == 51 && (item.Text[7] == "ITEM_useBomb" || item.Text[7] == "IuBb")
				seal := item.Text[7] == "ITEM_useSeal" || item.Text[7] == "IuSl"
				if (!doll && !magic && !recovery && !bomb && !seal && item.Fields[45] != 17) || item.Fields[63] == 0 {
					return false
				}
				if item.Fields[9] > 1 {
					item.Fields[9]--
				} else {
					l.Items[slot] = nil
				}
				packet = view.slots(v.inventoryPage, slot)
				return true
			}
			if item.Fields[65] > 0 || item.Fields[4]&0x30 != 0 {
				return false
			}
			item.Enabled = false
			l.Items[slot] = nil
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			packet = view.slots(v.inventoryPage, slot) + equipmentStatus(l)
			return true
		}
		pet := l.Pets[petSlot]
		if pet == nil || slot < 0 || slot >= len(pet.Equipment) {
			return false
		}
		item := pet.Equipment[slot]
		if item == nil || item.Fields[65] > 0 || item.Fields[4]&0x30 != 0 {
			return false
		}
		item.Enabled = false
		pet.Equipment[slot] = nil
		if l.RecalculatePet(petSlot, s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		record, err := view.petRecord(pet, slot)
		if err != nil {
			return false
		}
		status, err := petStatus(l, petSlot, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))))
		if err != nil {
			return false
		}
		packet = textPacket("iKe "+protocol.Number(int32(petSlot)), record) + status
		return true
	}) {
		return false
	}
	if packet != "" {
		s.sendSelection(p, []byte(packet))
	}
	return true
}
