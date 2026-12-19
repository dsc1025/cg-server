package game

import "fmt"

func (t battleTargets) randomSkill(pos int) bool {
	entry, a := t.actorAt(pos)
	if paid, ok := t.chargeSkill(pos); !paid || !ok {
		return ok
	}
	r, ok := t.rollEffect(a)
	if !ok {
		return true
	}
	target, ok := t.randomEffect(pos, r.mode, r.effect)
	if !ok || target < 0 {
		return ok
	}
	t.skillFame(a, 160, 10)
	cost, ok := t.skillCost(a)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|0|%X|a%X|", uint32(a.Commands[0].Tech), uint32(cost), uint32(r.effect), pos)) {
		return false
	}
	switch r.effect {
	case 0, 1, 2, 3, 4, 5, 6, 10:
		ok = t.randomConditions(pos, target, r)
	case 7:
		_, ok = t.randomPositions(pos, target)
	case 8, 9:
		ok = t.randomExit(pos, target, r.effect == 8)
	case 11:
		ok = t.randomRevive(pos, target)
	case 12, 13:
		if target < 20 {
			ok = t.randomSacrifice(target, r.effect == 13)
		}
	}
	if !ok || !t.Output.Append("FF|") {
		return false
	}
	if entry.Actor.Number >= 0 && a.State != 6 {
		entry.Fields[43] = r.update
	}
	return true
}

func (t battleTargets) randomRevive(pos, target int) bool {
	_, caster := t.actorAt(pos)
	var positions [41]int
	count, ok := t.reviveTargets(pos, target, &positions)
	if !ok {
		return false
	}
	for _, p := range positions[:count] {
		_, d := t.actorAt(p)
		if d == nil || d == caster {
			continue
		}
		v, flags := d.view(t.data.Enemies)
		var amount int32
		if flags&1 != 0 {
			if t.selection == nil {
				return false
			}
			rate := float32(float64(20+selectionIndex(t.selection, 11)) * .01)
			amount = max(1, int32(rate*float32(v.MaxHP)))
		}
		if !t.reviveOne(caster, p, 0, 0, amount) {
			return false
		}
	}
	return true
}

func (t battleTargets) randomRecall(p int) bool {
	e, a := t.actorAt(p)
	if a == nil || !t.available(p) || e.Actor.Mount == a {
		return true
	}
	if a.Player != nil {
		a = t.selectedPet(e)
		if a == nil {
			return true
		}
		p = t.positionOf(a.Number)
		e = t.AtPosition(p)
	}
	if e == nil || a.Pet == nil {
		return true
	}
	owner := t.Entry(a.Owner)
	if owner == nil || owner.Actor.Player == nil || owner.Actor.Player.State.DataFlags1&1 != 0 {
		return true
	}
	selected := t.selectedPet(owner)
	if selected == nil || selected == owner.Actor.Mount {
		return true
	}
	previous := int(owner.Actor.Player.State.DefaultPet)
	selected.Pet.Fields[70] = selected.Pet.Fields[70]&16 | 1
	owner.Actor.Player.State.DefaultPet = -1
	t.petChanged(owner.Actor.Number, previous, 0x3000000)
	if slot := t.Entry(selected.Number); slot != nil {
		slot.reset()
	}
	return t.Output.Append(fmt.Sprintf("%X|", p))
}

func (t battleTargets) randomExit(pos, target int, recall bool) bool {
	targets, ok := t.selectTargets(pos, target, recall)
	if !ok {
		return false
	}
	for _, p := range targets {
		if recall {
			if !t.randomRecall(p) {
				return false
			}
			continue
		}
		e, d := t.actorAt(p)
		if d == nil {
			continue
		}
		if t.selection == nil {
			return false
		}
		selectionIndex(t.selection, 100)
		t.zeroBattleHP(e, d)
		_, source := t.actorAt(pos)
		if source == nil {
			return false
		}
		if !t.accountSkillDeath(pos, source, d) {
			return false
		}
		keep := t.Type == 2 || t.Type == 1 && (d.Player != nil || d.Pet != nil)
		if d.Player == nil && d.Pet == nil && t.Type == 2 {
			d.Flags |= 1
		} else if !t.physicalDeath(e, d, 0) {
			return false
		}
		if keep {
			if d.Pet != nil && t.Type == 1 {
				if owner := t.Entry(d.Owner); owner != nil && owner.Actor.Player != nil {
					owner.Actor.Player.State.DeadPetCount++
				}
			}
			if d.Player != nil || d.Pet != nil {
				d.Commands[0].Action = 0
			}
			effects := t.effectsEntry(p)
			effects.consumeProtection()
			clear(effects.Fields[65:71])
		} else {
			source.countDefeat()
			d.State = 6
		}
		if !t.Output.Append(fmt.Sprintf("%X|f80020|", p)) {
			return false
		}
	}
	return true
}

func (t battleTargets) zeroBattleHP(e *BattleEntry, a *BattleActor) {
	v, _ := a.view(t.data.Enemies)
	t.directHeal(a, -v.HP)
	if e.Actor.Mount == a && e.Actor.Player != nil {
		e.Actor.Player.State.HP = 0
		if a.riding != nil {
			a.riding.current[0] = 0
		}
	}
}
