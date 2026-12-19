package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"slices"
	"strings"
)

type itemTarget struct {
	id     session.ID
	pet    game.Handle[game.OwnedPet]
	ground game.Handle[game.Object]
	scene  session.Scene
}

func frontCell(p *link, v *player) game.Cell {
	c := cell(p)
	dir := v.login.State.Dir & 7
	c.X += offsets[dir][0]
	c.Y += offsets[dir][1]
	return c
}

func (s *server) partyIDs(p *link, v *player) []session.ID {
	leader := v
	id := p.entry.ID
	if v.walk.follower {
		for _, other := range s.saves.players {
			if !other.walk.follower && slices.Contains(other.walk.members[:], id) && other.presence != nil {
				if a, ok := s.world.Player(other.presence.Actor); ok {
					id, leader = a.Session, other
					break
				}
			}
		}
	}
	ids := []session.ID{id}
	for _, member := range leader.walk.members {
		if member != (session.ID{}) && !slices.Contains(ids, member) {
			ids = append(ids, member)
		}
	}
	return ids
}

func (s *server) resolveTarget(p *link, v *player, ref itemTarget) (*link, *player, int) {
	target := s.links[ref.id.Slot]
	t := s.observer(target)
	if t == nil || target.entry.ID != ref.id || target.recipient.Scene != ref.scene || p.recipient.Scene != ref.scene {
		return nil, nil, -1
	}
	slot := -1
	if ref.pet != (game.Handle[game.OwnedPet]{}) {
		owned, ok := s.world.Pet(ref.pet)
		if !ok || owned.Owner != t.presence.Actor || owned.Bank || owned.Pet != t.login.Pets[owned.Slot] || owned.Pet.Fields[70] == 3 {
			return nil, nil, -1
		}
		slot = owned.Slot
	}
	if target != p && !slices.Contains(s.partyIDs(p, v), ref.id) && (frontCell(p, v) != cell(target) || t.walk.battle) {
		return nil, nil, -1
	}
	return target, t, slot
}

func (s *server) frontPet(p *link, v *player, ref itemTarget) *character.Pet {
	o, ok := s.world.Objects.Get(ref.ground)
	if !ok || ref.scene != p.recipient.Scene || o.Cell() != frontCell(p, v) {
		return nil
	}
	return s.world.GroundPet(ref.ground)
}

func (s *server) itemTargets(p *link, v *player, mode int, skill int32) string {
	party := s.partyIDs(p, v)
	v.targets = nil
	v.targetItem = nil
	add := func(id session.ID) {
		v.targets = append(v.targets, itemTarget{id: id, scene: p.recipient.Scene})
	}
	if mode != 0 || skill != 221 {
		add(p.entry.ID)
	}
	for _, id := range party {
		if id != p.entry.ID && s.table.Find(id) != nil {
			add(id)
		}
	}
	var payload strings.Builder
	var pets []itemTarget
	if mode != 2 {
		for i, h := range s.world.Objects.At(frontCell(p, v)) {
			if i >= 20 || len(v.targets)+len(pets) >= 10 {
				break
			}
			if pet := s.world.GroundPet(h); pet != nil {
				image := uint32(pet.Fields[2])
				if mode != 0 || skill != 221 && (skill != 222 || image-0x18a88 <= 999 || image-0x1a1f8 <= 999) {
					pets = append(pets, itemTarget{ground: h, scene: p.recipient.Scene})
				}
				continue
			}
			if mode == 0 && skill == 222 {
				continue
			}
			for _, slot := range s.slots {
				other := s.links[slot]
				t := s.observer(other)
				if t == nil || t.presence.Object != h || t.walk.battle || t.login.State.DataFlags1&8 == 0 || slices.Contains(party, other.entry.ID) {
					continue
				}
				add(other.entry.ID)
				payload.WriteString(prepared(t.login.State.Name, 127) + "|0|")
				break
			}
		}
	}
	for _, ref := range pets {
		pet := s.world.GroundPet(ref.ground)
		v.targets = append(v.targets, ref)
		payload.WriteString(prepared(pet.Text[0], 127) + "|1|")
	}
	if mode == 0 {
		return textPacket("ysVc", payload.String())
	}
	return textPacket("LY", payload.String())
}

func (s *server) receiveItemTargets(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	index := int(protocol.Integer(protocol.Field(q.fields, 1)))
	op := "nFV"
	switch q.fields[0] {
	case "as":
		return handled, []byte(s.itemTargets(p, v, 1, -1))
	case "iET":
		id := int32(-1)
		if index >= 0 && index < len(v.login.Skills) {
			id = v.login.Skills[index].ID
		}
		return handled, []byte(s.itemTargets(p, v, 0, id))
	case "McVa":
		op = "ND"
	}
	if index < 0 || index >= len(v.targets) {
		return handled, []byte(textPacket(op, ""))
	}
	ref := v.targets[index]
	if ref.ground != (game.Handle[game.Object]{}) {
		pet := s.frontPet(p, v, ref)
		if pet == nil {
			return handled, []byte(textPacket(op, ""))
		}
		v.targets = []itemTarget{ref}
		f := &pet.Fields
		return handled, []byte(textPacket(op, fmt.Sprintf("%s|%d|%d|%d|%d|%d|%d|", prepared(pet.Text[0], 127), f[8], f[38], f[9], pet.Status.Values[0], f[10], pet.Status.Values[1])))
	}
	target, t, slot := s.resolveTarget(p, v, ref)
	if t == nil {
		return handled, []byte(textPacket(op, ""))
	}
	v.targets = []itemTarget{ref}
	var b strings.Builder
	if slot < 0 {
		a := &t.login.State
		if target != p {
			fmt.Fprintf(&b, "%s|%d|%d|%d|%d|%d|%d|", prepared(a.Name, 127), a.Level, a.Injury, a.HP, t.login.Status.Values[0], a.ForcePoint, t.login.Status.Values[1])
		}
		for i := range 5 {
			pet := t.login.Pets[i]
			if pet == nil || pet.Fields[70] == 3 {
				continue
			}
			for _, h := range t.presence.Pets {
				owned, ok := s.world.Pet(h)
				if !ok || owned.Bank || owned.Pet != pet {
					continue
				}
				v.targets = append(v.targets, itemTarget{id: ref.id, pet: h, scene: ref.scene})
				if target != p {
					name := pet.Text[1]
					if name == "" {
						name = pet.Text[0]
					}
					f := pet.Fields
					fmt.Fprintf(&b, "%s|%d|%d|%d|%d|%d|%d|", prepared(name, 127), f[8], f[38], f[9], pet.Status.Values[0], f[10], pet.Status.Values[1])
				}
				break
			}
		}
	}
	return handled, []byte(textPacket(op, b.String()))
}
