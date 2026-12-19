package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) fieldPetNotice(h game.Handle[game.Object], remove bool) {
	o, ok := s.world.Objects.Get(h)
	if !ok {
		return
	}
	c := o.Cell()
	s.groundNotice(h, c, remove, false)
}

func (s *server) groundNotice(h game.Handle[game.Object], c game.Cell, remove, watched bool) {
	m := s.cfg.data.FindMap(point(c).Location)
	if m == nil {
		return
	}
	var source game.Recipient
	source.Scene.Map, source.Scene.Floor, source.Scene.Generation = c.Map, c.Floor, uint64(uint32(m.Sequence))
	source.X, source.Y = c.X, c.Y
	if watched && remove {
		s.viewers(source, true, func(p *link, _ *player) { s.sendRemoval(p, h.Number()) })
	} else if remove {
		packet := []byte(Numbers("uSB", int32(h.Number())))
		s.viewers(source, false, func(p *link, _ *player) { s.sendSelection(p, packet) })
	} else if record, err := s.objectRecord(h); err == nil && record != "" {
		s.nearbyPacket(source, nil, textPacket("nsY", record))
	}
}

func (s *server) fieldPet(v *player, slot int, now int32) bool {
	pet := v.login.Pets[slot]
	a := &v.login.State
	dir := a.Dir & 7
	c := game.Cell{Map: a.MapID, Floor: a.Floor, X: a.X + offsets[dir][0], Y: a.Y + offsets[dir][1]}
	if c.Map == 3 || !s.cfg.data.Walkable(point(c).Location, int(c.X), int(c.Y)) {
		return false
	}
	objects := s.world.Objects
	for _, h := range objects.At(c) {
		obj, ok := objects.Get(h)
		view := objects.Appearance(h)
		if ok && obj.Fields[0] == 1 && (view.Pet != nil || view.NPC != nil && view.NPC.WhichType != 1) {
			return false
		}
	}
	for _, id := range v.presence.Pets {
		owned, ok := s.world.Pet(id)
		if !ok || owned.Pet != pet || owned.Owner != v.presence.Actor || owned.Bank || owned.Slot != slot {
			continue
		}
		h, ok := objects.Add(game.Object{Fields: [12]int32{1, int32(id.Number()), c.Map, c.X, c.Y, c.Floor, 10: now}})
		if !ok {
			return false
		}
		if !objects.SetAppearance(h, game.Appearance{Pet: pet}) {
			objects.Remove(h)
			return false
		}
		v.presence.FieldPets[slot] = h
		f := &pet.Fields
		f[3], f[4], f[5], f[6], f[7], f[70] = c.Map, c.Floor, c.X, c.Y, (a.Dir+4)%8, 3
		return true
	}
	return false
}

func (s *server) recallPet(v *player, slot int) {
	h := v.presence.FieldPets[slot]
	if h != (game.Handle[game.Object]{}) {
		s.fieldPetNotice(h, true)
		s.world.Objects.Remove(h)
		v.presence.FieldPets[slot] = game.Handle[game.Object]{}
	}
	if pet := v.login.Pets[slot]; pet != nil {
		pet.Fields[70] = 0
	}
}

func (s *server) receivePetStates(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.walk.battle || s.world.HouseSaving(cell(p)) {
		return handled, nil
	}
	var states [5]int32
	for i := range states {
		states[i] = protocol.Integer(protocol.Field(q.fields, i+1))
	}
	riding := -1
	if v.walk.riding {
		riding = int(v.login.State.DefaultPet)
	}
	plan, ok := v.login.PlanPetStates(states, riding)
	if !ok {
		return handled, nil
	}
	var out string
	for slot, next := range plan.States {
		pet := v.login.Pets[slot]
		if pet == nil {
			continue
		}
		op := "IsSy " + protocol.Number(int32(slot))
		if pet.Fields[70] == 3 && next != 3 {
			s.recallPet(v, slot)
			out += maskedNumbers(op, 0x1000000, 0)
		} else if next == 3 && pet.Fields[70] != 3 {
			if s.fieldPet(v, slot, int32(q.now.Unix())) {
				out += maskedNumbers(op, 0x1000000, 3)
				s.fieldPetNotice(v.presence.FieldPets[slot], false)
			} else {
				next = 0
			}
		}
		pet.Fields[70] = next
		out += maskedNumbers(op, 0x1000000, next)
	}
	v.login.State.DefaultPet = int32(plan.Battle)
	if v.displaySlot != plan.Display {
		if v.displaySlot == -1 {
			v.petFrame, v.petDirection = -1, v.login.State.Dir
		}
		v.displaySlot = plan.Display
		record, err := s.playerRecord(v)
		if err != nil {
			return failed, nil
		}
		notice := textPacket("nsY", record) + v.injuryPacket()
		s.nearbyPacket(p.recipient, p, notice)
		out += notice
	}
	return handled, []byte(out)
}
