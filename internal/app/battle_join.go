package app

import (
	"github.com/dsc1025/cg-server/internal/game"
)

func (s *server) enterSelectedPet(b *game.BattleRuntime, v *player, side, slot int) bool {
	l := &v.login
	selected := int(l.State.DefaultPet)
	if selected == -1 {
		return true
	}
	pet := l.Pets[selected]
	if pet == nil || pet.Flags&1 != 0 || pet.Fields[9] < 1 {
		l.State.DefaultPet = -1
		return true
	}
	for _, id := range v.presence.Pets {
		owned, ok := s.world.Pet(id)
		if !ok || owned.Bank || owned.Slot != selected || owned.Owner != v.presence.Actor || owned.Pet != pet {
			continue
		}
		rider := &b.Roster[side][slot].Actor
		index, status := b.Insert(side, 0, game.BattleActor{Number: id.Number(), Owner: rider.Number, Pet: pet})
		if status != 0 {
			return true
		}
		if !v.walk.riding {
			snapshotDurability(pet.Equipment[:])
			return true
		}
		entry := &b.Roster[side][index]
		mount := entry.Actor
		entry.Fields[0] += 100
		entry.Fields[2] = 0
		entry.Actor = game.BattleActor{Number: -1, Owner: -1}
		rider.Mount = &mount
		saved := *pet
		var enabled [5]bool
		for i, item := range pet.Equipment {
			if item != nil {
				enabled[i] = item.Enabled
			}
		}
		if l.RecalculatePet(selected, s.cfg.data, s.cfg.primary) != nil || !b.BeginRiding(rider, s.cfg.data, saved.Fields[9], saved.Fields[10]) {
			*pet = saved
			for i, item := range pet.Equipment {
				if item != nil {
					item.Enabled = enabled[i]
				}
			}
			return false
		}
		snapshotDurability(pet.Equipment[:])
		return true
	}
	l.State.DefaultPet = -1
	return true
}

func (s *server) joinBattleTarget(p, target *link) int {
	other := s.observer(target)
	if other == nil {
		return -1
	}
	h := other.battle
	b, ok := s.world.Battle(h)
	if !ok {
		return 7
	}
	e := b.Entry(other.presence.Actor.Number())
	if q, _ := s.battlePlayer(h, e); q != target {
		return 7
	}
	side := int(e.Fields[1])
	if side < 0 || side > 1 {
		return 3
	}
	if code := s.joinBattle(h, p, side); code != 0 {
		return code
	}
	v := s.observer(p)
	actor := &b.Entry(v.presence.Actor.Number()).Actor
	actor.State = 5
	if actor.Mount != nil {
		actor.Mount.State = 5
	}
	for i := 5; i < 10; i++ {
		a := &b.Roster[side][i].Actor
		if a.Pet != nil && a.Owner == actor.Number {
			a.State = 5
		}
	}
	return 0
}
