package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"time"
)

func mailCenter(c game.Cell) bool {
	return c.Map == 0 && (c.Floor == 11032 || uint32(c.Floor-59600) < 60)
}

func (s *server) mailWalkable(c game.Cell) bool {
	return s.contains(c) && s.cfg.data.Walkable(point(c).Location, int(c.X), int(c.Y))
}

func (s *server) mailPosition(c game.Cell) game.Cell {
	for range 10 {
		d := c
		d.X += int32(s.itemRoll(-1, 1))
		d.Y += int32(s.itemRoll(-1, 1))
		if s.mailWalkable(d) {
			return d
		}
	}
	return c
}

func (s *server) mailVacant(c game.Cell, pet bool) bool {
	if !s.mailWalkable(c) {
		return false
	}
	for _, h := range s.world.Objects.At(c) {
		o, ok := s.world.Objects.Get(h)
		if !ok {
			continue
		}
		item := s.world.Objects.Appearance(h).Item
		if o.Fields[0] == 3 || pet && o.Fields[0] == 1 || item != nil && item.Fields[4]&4 == 0 {
			return false
		}
	}
	return true
}

func (s *server) moveMail(m *petDelivery, c game.Cell, mode, now int32) bool {
	if !s.mailWalkable(c) {
		return false
	}
	s.fieldPetNotice(m.object, true)
	ok := s.world.MoveMailPet(m.object, c, mode, now)
	if ok && mode == 3 {
		s.mailEffect(m.object, s.world.Objects.Appearance(m.object).Pet, c, 0, 1)
		return true
	}
	s.fieldPetNotice(m.object, false)
	return ok
}

func (s *server) centerMail(m *petDelivery, now int32) {
	for range 100 {
		c := game.Cell{Floor: 1539, X: int32(5 + 21*s.itemRoll(0, 1) + s.itemRoll(0, 17)), Y: int32(s.itemRoll(2, 20))}
		if !s.mailVacant(c, true) {
			continue
		}
		if s.world.MailAttachment(m.object) != nil {
			if _, ok := s.world.DropMailAttachment(m.object, nil, now); !ok {
				return
			}
		}
		if s.moveMail(m, c, 7, now) {
			if p, v := s.onlineCharacter(m.Sender); v != nil {
				s.sendSelection(p, []byte(s.mailNotice(1313, "")))
			}
		}
		return
	}
}

func (s *server) dropMailItem(m *petDelivery, pet *character.Pet, at game.Cell, now int32) bool {
	item := s.world.MailAttachment(m.object)
	if item == nil {
		return true
	}
	if item.Fields[53] != 1 && at.Map != 3 {
		for i := 0; i < 9; i++ {
			c := at
			if i < 8 {
				d := offsets[(int(pet.Fields[7])+i)&7]
				c.X += d[0]
				c.Y += d[1]
			}
			if !s.mailVacant(c, false) {
				continue
			}
			if h, ok := s.world.DropMailAttachment(m.object, &c, now); ok {
				s.fieldPetNotice(h, false)
				return true
			}
			break
		}
	}
	_, ok := s.world.DropMailAttachment(m.object, nil, now)
	return ok
}

func (s *server) returnMail(m *petDelivery, pet *character.Pet, p *link, v *player, c game.Cell, now int32) {
	if !s.mailWalkable(c) {
		return
	}
	if s.world.MailAttachment(m.object) != nil {
		if v == nil || !s.giveMailItem(m, p, v, true, now) {
			if !s.dropMailItem(m, pet, c, now) {
				return
			}
		}
	}
	if !s.moveMail(m, c, 6, now) || v == nil {
		return
	}
	id := int32(1303)
	if !m.delivered {
		id = 1302
	}
	out := s.mailNotice(id, mailPetName(pet))
	switch pet.Fields[65] {
	case 1:
		if m.delivered {
			out += s.mailNotice(1300, "")
		} else {
			out += s.mailNotice(1311, "")
		}
	case 2:
		if m.delivered {
			out += s.mailNotice(1310, "")
		} else {
			out += s.mailNotice(1312, "")
		}
	case 3:
		if m.delivered {
			out += s.mailNotice(1309, "")
		}
	}
	s.sendSelection(p, []byte(out))
}

func mailDelay(route int32) uint32 {
	if uint32(route) >= 4 {
		return 600
	}
	return [4]uint32{5, 30, 120, 240}[route]
}

func (s *server) stepMail(m *petDelivery, pet *character.Pet, at time.Time) {
	f := &pet.Fields
	now := int32(at.Unix())
	elapsed := uint32(now - f[58])
	switch f[56] {
	case 2:
		delay := mailDelay(m.Route)
		deadline := uint32(f[58]) + delay
		if uint32(now) <= deadline {
			return
		}
		p, v := s.onlineCharacter(m.Recipient)
		if v != nil && v.login.State.Name == m.target {
			if v.walk.battle || v.login.State.OtherFlags&0x40 != 0 {
				if uint32(now) > deadline-60 {
					f[56], f[58], f[40] = 4, now, 500
				}
				return
			}
			c := cell(p)
			blocked := c.Map >= 1 && c.Map <= 3
			for _, rule := range s.cfg.data.MailImpossible {
				if rule[1] == c.Map && rule[2] == c.Floor {
					blocked = true
					break
				}
			}
			if !blocked {
				if mailCenter(c) {
					s.centerMail(m, now)
					return
				}
				if s.moveMail(m, s.mailPosition(c), 3, now) {
					s.deliverPetMail(m, pet, p, v, at)
					return
				}
			}
		}
		if uint32(now) > deadline+30 {
			f[56], f[58], f[40] = 4, now, 500
		}
		return
	case 3:
		if elapsed > 10 {
			f[56], f[58], f[40] = 4, now, 500
		}
		return
	}
	p, v := s.onlineCharacter(m.Sender)
	if v != nil && v.login.State.Name != pet.Text[4] {
		v = nil
	}
	var owner game.Cell
	here := game.Cell{Map: f[3], Floor: f[4], X: f[5], Y: f[6]}
	distance := int32(1 << 30)
	if v != nil {
		owner = cell(p)
		if owner.Map == here.Map && owner.Floor == here.Floor {
			distance = max(owner.X-here.X, here.X-owner.X, owner.Y-here.Y, here.Y-owner.Y)
		}
		if f[56] <= 5 && (v.walk.battle || v.login.State.OtherFlags&0x40 != 0) {
			return
		}
	}
	approach := func() bool {
		dir := toward(owner.X-here.X, owner.Y-here.Y)
		if dir < 0 {
			return false
		}
		return s.stepPet(m.object, dir, 100) == 0
	}
	switch f[56] {
	case 4:
		if distance < 2 {
			s.returnMail(m, pet, p, v, here, now)
			return
		}
		if distance < 12 && m.steps < 50 && approach() {
			m.steps++
			return
		}
		s.moveMail(m, game.Cell{Floor: 888, X: 3, Y: 3}, 5, now)
	case 5:
		if v != nil {
			if mailCenter(owner) {
				s.centerMail(m, now)
			} else {
				s.returnMail(m, pet, p, v, s.mailPosition(owner), now)
			}
		} else if elapsed > 18000 {
			if mailCenter(m.origin) || !s.mailWalkable(m.origin) {
				s.centerMail(m, now)
			} else {
				s.returnMail(m, pet, nil, nil, m.origin, now)
			}
		}
	case 6:
		if s.world.MailAttachment(m.object) != nil {
			s.returnMail(m, pet, p, v, here, now)
			return
		}
		if elapsed > 1800 {
			s.centerMail(m, now)
		} else if v != nil && distance >= 12 {
			if mailCenter(owner) {
				s.centerMail(m, now)
			} else {
				s.moveMail(m, s.mailPosition(owner), 6, now)
			}
		}
	case 7:
		if elapsed > 604800 {
			s.fieldPetNotice(m.object, true)
			if s.world.ReleaseGround(m.object) && v != nil {
				s.sendSelection(p, []byte(s.mailNotice(1314, "")))
			}
		} else if distance > 1 && owner.Map == 0 && owner.Floor == 1539 && uint32(owner.X-5) < 39 && uint32(owner.Y-2) < 19 {
			approach()
		}
	}
}

func (m *petDelivery) due(at time.Time, interval int32) bool {
	elapsed := uint32(at.UnixMicro() - m.last.UnixMicro())
	return interval > 0 && int64(interval)*1000 <= int64(elapsed)
}

func (s *server) tickPetMail(t game.Tick) error {
	if t.Draining {
		return nil
	}
	remaining := s.petMail[:0]
	at := t.GameTime()
	now := at.Unix()
	scan := now > s.petLogLastScan+300
	if scan {
		s.petLogLastScan = now
	}
	for i := range s.petMail {
		m := &s.petMail[i]
		pet := s.world.Objects.Appearance(m.object).Pet
		if pet == nil || pet.Fields[56] == 0 {
			continue
		}
		if scan {
			idle, interval := int64(pet.Fields[58]), pet.Fields[40]
			if idle+20 < now && (s.petLogEnabled || interval < 1 || interval > 5000 || idle+86400 < now || m.last.Unix() == idle) {
				if obj, ok := s.world.Objects.Get(m.object); ok {
					s.cfg.events.print("PetMail number=%d name=%s registration=%d mode=%d idle=%d interval=%d watch=1", obj.Fields[1], pet.Text[0], pet.Fields[48], pet.Fields[56], idle, interval)
				}
			}
		}
		if m.due(at, pet.Fields[40]) {
			m.last = at
			s.stepMail(m, pet, at)
		}
		if s.world.Objects.Appearance(m.object).Pet == pet {
			remaining = append(remaining, *m)
		}
	}
	clear(s.petMail[len(remaining):])
	s.petMail = remaining
	return nil
}
