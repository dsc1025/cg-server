package app

import (
	"errors"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"time"
)

func (s *server) dropCell(p *link, v *player, gold int32, pet bool) (game.Cell, game.Handle[game.Object], bool) {
	origin := cell(p)
	var zero game.Handle[game.Object]
	for i := range 9 {
		c := origin
		if i != 1 {
			dir := (int(v.login.State.Dir) + max(0, i-1)) & 7
			c.X += offsets[dir][0]
			c.Y += offsets[dir][1]
		}
		if !s.contains(c) || !s.cfg.data.Walkable(point(c).Location, int(c.X), int(c.Y)) {
			continue
		}
		blocked := false
		for _, h := range s.world.Objects.At(c) {
			o, ok := s.world.Objects.Get(h)
			if !ok {
				continue
			}
			a := s.world.Objects.Appearance(h)
			switch o.Fields[0] {
			case 1:
				blocked = pet
			case 2:
				blocked = a.Item != nil && a.Item.Fields[4]&4 == 0
			case 3:
				if gold > 0 && o.Fields[1] >= 0 && o.Fields[1] <= s.goldLimit()-gold {
					return c, h, true
				}
				blocked = true
			}
			if blocked {
				break
			}
		}
		if !blocked {
			return c, zero, true
		}
	}
	return origin, zero, pet
}

func (s *server) goldLimit() int32 {
	return min(214748, max(1, s.cfg.primary.Integer("maxgoldhave", 1))) * 10000
}

func (s *server) receiveGround(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle || s.world.HouseSaving(cell(p)) {
		return handled, nil
	}
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	s.verifyWalk(p, v, n(1), n(2))
	now := int32(q.now.Unix())
	s.expireInventory(p, v, now)
	switch q.fields[0] {
	case "fIM":
		return handled, []byte(s.pickup(p, v, n(3), q.now))
	case "woz":
		return handled, []byte(s.dropGold(p, v, n(3), now))
	case "FvWm":
		return handled, []byte(s.dropPet(p, v, int(n(3)), now))
	}
	if uint32(n(3)-1) < 5 {
		return handled, nil
	}
	slot := int(n(4))
	if slot > 7 {
		slot += 20 * v.inventoryPage
	}
	return handled, []byte(s.dropItem(p, v, slot, now, false))
}

func (s *server) dropGold(p *link, v *player, amount, now int32) string {
	if cell(p).Map == 3 {
		return textPacket("Zd", s.cfg.messages[531])
	}
	a := &v.login.State
	if amount <= 0 || amount > a.Gold || amount > s.goldLimit() {
		return ""
	}
	c, h, ok := s.dropCell(p, v, amount, false)
	if !ok {
		return textPacket("Zd", s.cfg.messages[528])
	}
	if o, found := s.world.Objects.Get(h); found {
		if !s.world.Objects.SetGold(h, o.Fields[1]+amount) {
			return ""
		}
	} else {
		h, ok = s.world.DropGold(c, amount, now)
		if !ok {
			return ""
		}
	}
	a.Gold -= amount
	s.fieldPetNotice(h, false)
	s.watchGround(p, v, 53)
	return maskedNumbers("aPc", -0x78000000, a.Gold)
}

func (s *server) dropPet(p *link, v *player, slot int, now int32) string {
	pet := v.login.Pets[slot]
	if slot < 0 || slot >= 5 || pet == nil || pet.Fields[56] != 0 {
		return ""
	}
	c := cell(p)
	if pet.Fields[70] == 3 {
		o, ok := s.world.Objects.Get(v.presence.FieldPets[slot])
		if !ok {
			return ""
		}
		c = o.Cell()
	} else {
		c, _, _ = s.dropCell(p, v, 0, true)
	}
	if c.Map == 3 && !s.world.CanPlaceHouse(v.presence, &v.login, c, now, pet) {
		return textPacket("Zd", s.cfg.messages[530])
	}
	battle := v.login.State.DefaultPet == int32(slot)
	h, ok := s.world.DropAsset(v.presence, &v.login, c, slot, true, now, v.petEat[slot], func() bool { return true })
	if !ok {
		return ""
	}
	v.petEat[slot] = 0
	if battle {
		if out := s.dismount(p, v); out != "" {
			s.sendSelection(p, []byte(out))
		}
	}
	if v.displaySlot == slot {
		v.displaySlot = -1
		if rec, err := s.playerRecord(v); err == nil {
			s.nearbyPacket(p.recipient, nil, textPacket("nsY", rec)+v.injuryPacket())
		}
	}
	s.fieldPetNotice(h, false)
	out, _ := s.petSlotPackets(inventoryView{s.cfg, &v.login, now}, slot, false)
	return out
}

func (s *server) dropItem(p *link, v *player, slot int, now int32, bury bool) string {
	l := &v.login
	if slot < 0 || slot >= min(len(l.Items), int(l.State.ItemLimit)) || l.Items[slot] == nil {
		return ""
	}
	item := l.Items[slot]
	c := cell(p)
	deleted := item.Fields[53] == 1
	if !deleted {
		if c.Map == 3 && (bury || !s.world.CanPlaceHouse(v.presence, l, c, now, nil)) {
			return textPacket("Zd", s.cfg.messages[529])
		}
		if bury {
			if !s.cfg.data.Walkable(point(c).Location, int(c.X), int(c.Y)) {
				return textPacket("Zd", s.cfg.messages[540])
			}
			for _, h := range s.world.Objects.At(c) {
				if other := s.world.Objects.Appearance(h).Item; other != nil && other.Fields[4]&4 != 0 {
					return textPacket("Zd", s.cfg.messages[540])
				}
			}
		} else {
			var ok bool
			c, _, ok = s.dropCell(p, v, 0, false)
			if !ok {
				return textPacket("Zd", s.cfg.messages[527])
			}
		}
	}
	var out, notice string
	edit := func() bool {
		if item.Text[10] == "IdDc" || item.Text[10] == "ITEM_dropDice" {
			roll := int32(s.itemRoll(0, 5))
			item.Fields[70], item.Fields[1], item.Text[1] = item.Fields[1], 0x6795+roll, s.cfg.messages[966+roll]
		}
		if bury {
			item.Fields[4] |= 4
		}
		view := inventoryView{s.cfg, l, now}
		out = view.slots(v.inventoryPage, slot)
		if bury && !deleted {
			out += Numbers("TFCu", 3) + s.shovelMessage(c, item, 1274)
		}
		if slot < 8 || item.Fields[63] != 0 && item.Fields[16] != 0 || item.Fields[45] == 22 && item.Fields[47] > 0 {
			if l.Recalculate(s.cfg.data, s.cfg.primary) != nil {
				return false
			}
			out += equipmentStatus(l)
			rec, err := s.playerRecord(v)
			if err != nil {
				return false
			}
			notice = textPacket("nsY", rec)
			out += notice
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	}
	if deleted {
		if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
			l.Items[slot] = nil
			return edit()
		}) {
			return ""
		}
	} else {
		h, ok := s.world.DropAsset(v.presence, l, c, slot, false, now, 0, edit)
		if !ok {
			return ""
		}
		if !bury {
			s.fieldPetNotice(h, false)
			s.watchGround(p, v, 53)
		}
	}
	if slot == 7 {
		out += s.dismount(p, v)
	}
	if notice != "" {
		s.nearbyPacket(p.recipient, p, notice)
	}
	return out
}

func (s *server) expireWatched(h game.Handle[game.Object], p *link) bool {
	if !s.world.GroundActive(h) || s.world.FrozenGround(h) {
		return false
	}
	o, _ := s.world.Objects.Get(h)
	elapsed := s.watchTime - o.Fields[10]
	var notice string
	switch o.Fields[0] {
	case 1:
		if p == nil || s.world.GroundPet(h) == nil || o.Fields[2] == 3 || elapsed <= s.cfg.setup.Numbers["petdeletetime"] {
			return false
		}
	case 2:
		item := s.world.GroundItem(h)
		if item == nil {
			return false
		}
		switch item.Text[6] {
		case "ITEM_DeleteTimeWatched", "IDTW":
			switch o.Fields[2] {
			case 1:
				if elapsed < 1200 {
					return false
				}
			case 3:
				return false
			default:
				if uint32(elapsed) < uint32(s.cfg.runtime.Rules.ItemDeleteTime/time.Second) {
					return false
				}
			}
			if item.Fields[3] == 27 && o.Fields[2] != -1 {
				s.expireBox(h, o.Cell())
			}
		case "ITEM_DeleteByWatched", "IDBW":
			if p != nil {
				name := item.Text[0]
				if item.Fields[63] != 0 {
					name = item.Text[1]
				}
				if len(name) >= 32 {
					s.itemWatchErr = errors.New("invalid watched item name")
				} else {
					notice = textPacket("Zd", fmt.Sprintf(s.cfg.messages[1350], name))
				}
			}
		default:
			return false
		}
	case 3:
		limit := s.cfg.setup.Numbers["golddeletetime"]
		stamp := int64(o.Fields[11])<<32 | int64(uint32(o.Fields[10]))
		if limit == 0 || int64(s.watchTime)-stamp <= int64(limit) {
			return false
		}
	default:
		return false
	}
	if notice != "" {
		s.sendSelection(p, []byte(notice))
		if p.entry.Closing {
			s.itemWatchErr = errors.New("watched item notification failed")
		}
	}
	if !s.world.ReleaseGround(h) {
		s.itemWatchErr = errors.New("watched object release failed")
		return false
	}
	s.groundNotice(h, o.Cell(), true, true)
	return true
}

func (s *server) checkWatches(game.Tick) error {
	if s.petWatchErr != nil {
		return s.petWatchErr
	}
	if s.inventoryErr != nil {
		return s.inventoryErr
	}
	return s.itemWatchErr
}
