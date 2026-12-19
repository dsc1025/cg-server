package game

import (
	"fmt"
	"maps"
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func RidingSnapshot(h Handle[BattleRuntime], l *character.Login) *character.Login {
	if h.pool == nil || l == nil {
		return l
	}
	b, ok := h.pool.Lookup(h)
	if !ok {
		return l
	}
	for side := range b.Roster {
		for slot := 0; slot < 5; slot++ {
			a := &b.Roster[side][slot].Actor
			if a.Player != l || a.Mount == nil || a.Mount.riding == nil {
				continue
			}
			m := a.Mount
			for i, p := range l.Pets {
				if p == nil || p != m.Pet {
					continue
				}
				login, pet := *l, *p
				login.Pets = maps.Clone(l.Pets)
				pet.Fields[9], pet.Fields[10] = m.riding.current[0], m.riding.current[1]
				pet.Status = m.riding.unmounted
				login.Pets[i] = &pet
				return &login
			}
		}
	}
	return l
}

type ridingResources struct {
	current, limit [2]int32
	unmounted      character.Status
}

func (b *BattleRuntime) BeginRiding(rider *BattleActor, d *resource.Data, hp, fp int32) bool {
	if rider == nil || rider.Player == nil || rider.Mount == nil || rider.Mount.Pet == nil || rider.Mount.riding != nil || d == nil || d.Skills == nil {
		return false
	}
	m := rider.Mount
	p, l := m.Pet, rider.Player
	tech := int32(-1)
	for _, id := range p.Skills {
		if id >= 40330 && id <= 40332 {
			tech = max(tech, id)
		}
	}
	var rate int32
	if idx, found := d.Skills.TechIndex[tech]; tech >= 0 && found {
		if idx < 0 || idx >= len(d.Skills.Techs) {
			return false
		}
		record := &d.Skills.Techs[idx]
		if _, text, ok := strings.Cut(record.Text[2], "DD:"); ok {
			fmt.Sscanf(text, "%d", &rate)
			rate, ok = b.skillOption(rider, d, record, "DD:", rate)
			if !ok {
				return false
			}
		}
	}
	// Battle entry initializes both pet limits to zero, unlike mounting in combat.
	m.riding = &ridingResources{current: [2]int32{hp, fp}, unmounted: p.Status}
	p.Status = p.RidingStatus(&l.Status, rate)
	p.Fields[9] = min(hp+l.State.HP, p.Status.Values[0])
	p.Fields[10] = min(fp+l.State.ForcePoint, p.Status.Values[1])
	return true
}

func (a *BattleActor) splitRidingResource(index int) {
	m := a.Mount
	if m == nil || m.riding == nil || a.Player == nil || m.Pet == nil {
		return
	}
	owner := &a.Player.State.HP
	minimum := int32(1)
	if index == 1 {
		owner = &a.Player.State.ForcePoint
		minimum = 0
	}
	backup := &m.riding.current[index]
	limit := m.riding.limit[index]
	total := m.Pet.Fields[9+index]
	maximum := a.Player.Status.Values[index]
	switch {
	case total < 1:
		*owner, *backup = 0, 0
		return
	case total >= m.Pet.Status.Values[index]:
		*owner, *backup = maximum, limit
		return
	}
	previous := *owner + *backup
	if previous == total {
		return
	}
	diff := max(previous, total) - min(previous, total)
	half := diff >> 1
	ownerPart, petPart := half, diff-half
	if previous > total && *backup < *owner || previous < total && *owner < *backup {
		ownerPart, petPart = petPart, ownerPart
	}
	if previous > total {
		*owner -= ownerPart
		*backup -= petPart
		if *owner < minimum {
			*owner, *backup = minimum, total-minimum
		}
		if *backup < 0 {
			*owner, *backup = total, 0
		}
	} else {
		*owner += ownerPart
		*backup += petPart
		if *owner > maximum {
			*owner, *backup = maximum, total-maximum
		}
		if *backup > limit {
			*owner, *backup = total-limit, limit
		}
	}
}

func (a *BattleActor) EndRidingBattle() {
	m := a.Mount
	if m == nil || m.riding == nil || m.Pet == nil || a.Player == nil {
		return
	}
	p := m.Pet
	hp, fp := m.riding.current[0], m.riding.current[1]
	a.Player.State.HP = max(1, p.Fields[9]-hp)
	a.Player.State.ForcePoint = max(1, p.Fields[10]-fp)
	p.Fields[9], p.Fields[10] = max(1, hp), max(1, fp)
	p.Status = m.riding.unmounted
	m.riding = nil
}
