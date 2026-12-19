package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"time"
)

func (s *server) pickup(p *link, v *player, direction int32, at time.Time) string {
	now := int32(at.Unix())
	if s.world.HouseSaving(cell(p)) {
		return ""
	}
	cells := []game.Cell{cell(p)}
	if direction >= 0 {
		if v.login.State.Dir != direction {
			v.login.State.Dir = direction & 7
			s.motion(p, v, 50)
		}
		cells = []game.Cell{frontCell(p, v), cell(p)}
	}
	var reply string
nextCell:
	for _, c := range cells {
		objects := s.world.Objects.At(c)
		for pass := range 2 {
			for _, h := range objects {
				o, ok := s.world.Objects.Get(h)
				if !ok {
					continue
				}
				view := s.world.Objects.Appearance(h)
				var out string
				var result int
				switch {
				case view.Pet != nil:
					out, result = s.pickPet(p, v, h, view.Pet, pass == 1, now)
				case pass == 0:
					continue
				case view.Item != nil && view.Item.Fields[4]&4 == 0:
					out, result = s.pickItem(p, v, h, view.Item, at)
				case o.Fields[0] == 3:
					out, result = s.pickGold(p, v, h, o.Fields[1])
				case view.NPC != nil && view.NPC.WhichType == 41:
					if n := s.world.NPC(h); n != nil {
						s.pickBossBox(p, v, n, now)
						return reply
					}
				}
				reply += out
				if result > 0 {
					return reply
				}
				if result < 0 {
					continue nextCell
				}
			}
		}
	}
	return reply
}

func (s *server) pickGold(p *link, v *player, h game.Handle[game.Object], amount int32) (string, int) {
	if !s.world.GroundActive(h) {
		return "", -1
	}
	a := &v.login.State
	take := min(amount, s.goldLimit()-a.Gold)
	if take <= 0 {
		return textPacket("Zd", s.cfg.messages[507]), 1
	}
	if take == amount {
		s.fieldPetNotice(h, true)
		if !s.world.ReleaseGround(h) {
			return "", -1
		}
	} else {
		if !s.world.Objects.SetGold(h, amount-take) {
			return "", -1
		}
		s.fieldPetNotice(h, false)
	}
	a.Gold += take
	s.watchGround(p, v, 52)
	return maskedNumbers("aPc", -0x78000000, a.Gold) + textPacket("Zd", fmt.Sprintf(s.cfg.messages[508], take)), 1
}

func (s *server) pickPet(p *link, v *player, h game.Handle[game.Object], pet *character.Pet, alternate bool, now int32) (string, int) {
	l := &v.login
	f := &pet.Fields
	name := pet.Text[1]
	if name == "" {
		name = pet.Text[0]
	}
	msg := textPacket("Zd", fmt.Sprintf(s.cfg.messages[506], name))
	if f[70] >= 1 && f[70] <= 3 {
		for slot, obj := range v.presence.FieldPets {
			if obj == h && l.Pets[slot] == pet {
				s.recallPet(v, slot)
				f[55] = 0
				return maskedNumbers("IsSy "+protocol.Number(int32(slot)), 0x1000000, 0) + msg, 1
			}
		}
		return textPacket("Zd", s.cfg.messages[1507]), -1
	}
	slot := 0
	for slot < 5 && l.Pets[slot] != nil {
		slot++
	}
	if slot == 5 {
		return textPacket("Zd", s.cfg.messages[510]), -1
	}
	limit := s.cfg.primary.Integer("petpickchecklv", 5)
	if alternate {
		limit = 5
	}
	var reject int32
	switch {
	case f[8]-l.State.Level > limit:
		reject = 511
	case pet.Text[1] != "" && pet.Text[2] != "" && pet.Text[2] != l.State.CDKey:
		reject = 512
	case f[56] != 0 && (f[56] < 6 || pet.Text[3] != l.State.CDKey || !alternate && pet.Text[4] != l.State.Name):
		reject = 535
	}
	if reject != 0 {
		if !alternate {
			return "", 0
		}
		return textPacket("Zd", s.cfg.messages[reject]), -1
	}
	var out string
	eat, ok := s.world.PickAsset(v.presence, l, h, slot, func() bool {
		if !alternate || f[56] != 0 {
			f[56], f[58] = 0, 0
		}
		f[55] = 0
		pet.Flags &^= 1
		if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
			return false
		}
		var err error
		out, err = s.petSlotPackets(inventoryView{s.cfg, l, now}, slot, false)
		if err != nil {
			return false
		}
		preview := p.stream
		_, err = preview.Encode([]byte(out+msg), s.dict, false)
		return err == nil
	})
	if !ok {
		return "", -1
	}
	v.petEat[slot] = eat
	s.nearbyPacket(p.recipient, nil, Numbers("uSB", int32(h.Number())))
	return out + msg, 1
}

func freeInventory(l *character.Login, page int) int {
	limit := min(len(l.Items), int(l.State.ItemLimit))
	for _, start := range [...]int{8 + 20*page, 8} {
		for i := start; i < limit; i++ {
			if l.Items[i] == nil {
				return i
			}
		}
	}
	return -1
}

func (s *server) showGroundItem(h game.Handle[game.Object], item *character.Item) {
	for _, slot := range s.slots {
		other := s.observer(s.links[slot])
		if other == nil || other.login.State.Registration != item.Fields[70] || other.login.State.CDKey != item.Text[3] {
			continue
		}
		items := other.login.Items
		index := int(item.Fields[71])
		for i := 8; i < len(items); i++ {
			index++
			if index < 8 || index >= len(items) {
				index = 8
			}
			selected := items[index]
			if selected == nil {
				continue
			}
			name := selected.Text[0]
			if selected.Fields[63] != 0 {
				name = selected.Text[1]
			}
			item.Fields[71], item.Fields[1] = int32(index), selected.Fields[1]
			item.Text[1] = "##" + shortField(name, 29)
			s.fieldPetNotice(h, false)
			return
		}
	}
}

func (s *server) pickItem(p *link, v *player, h game.Handle[game.Object], item *character.Item, at time.Time) (string, int) {
	now := int32(at.Unix())
	l := &v.login
	show := item.Text[11] == "PickupShowWindow" || item.Text[11] == "PSWn"
	if show && len(item.Text[3]) >= 2 && (item.Text[3] != l.State.CDKey || item.Fields[70] != l.State.Registration) {
		s.showGroundItem(h, item)
		return "", 1
	}
	if item.Text[11] == "ITEMBOX_prepickupfunc" || item.Text[11] == "IBpp" {
		if item.Fields[3] != 27 {
			return s.openBox(p, v, h, item, at, -1, -1)
		}
		return "", 1
	}
	buried := item.Fields[4]&4 != 0
	slot := freeInventory(l, v.inventoryPage)
	if slot < 0 {
		if buried {
			return textPacket("Zd", s.cfg.messages[1273]), -1
		}
		return textPacket("Zd", s.cfg.messages[509]), -1
	}
	if item.Text[12] == "ITEMBOX_pickupfunc" || item.Text[12] == "IBpf" {
		return s.openBox(p, v, h, item, at, -1, slot)
	}
	var out string
	_, ok := s.world.PickAsset(v.presence, l, h, slot, func() bool {
		if show && len(item.Text[3]) >= 2 {
			item.Fields[1], item.Text[1] = item.Fields[72], item.Text[0]
		}
		if item.Text[11] == "ITEM_pickupDice" || item.Text[11] == "IpDc" {
			item.Fields[1], item.Text[1] = item.Fields[70], item.Text[0]
		}
		item.Fields[4] &^= 4
		view := inventoryView{s.cfg, l, now}
		out = view.slots(v.inventoryPage, slot)
		if item.Fields[63] != 0 && item.Fields[16] != 0 {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			out += periodicStatus(l)
		}
		name := item.Text[0]
		if item.Fields[63] != 0 {
			name = item.Text[1]
		}
		if buried {
			out += s.shovelMessage(cell(p), item, 1272)
		} else {
			out += textPacket("Zd", fmt.Sprintf(s.cfg.messages[506], name))
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	})
	if !ok {
		return "", -1
	}
	s.nearbyPacket(p.recipient, nil, Numbers("uSB", int32(h.Number())))
	s.watchGround(p, v, 52)
	return out, 1
}
