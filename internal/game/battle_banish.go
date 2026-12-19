package game

import "fmt"

func (t battleTargets) forceExit(e *BattleEntry) bool {
	a := &e.Actor
	switch {
	case a.Player != nil:
		if p := t.selectedPet(e); p != nil {
			p.State = 6
		}
		if a.Mount != nil {
			a.Mount.State = 6
		}
		s := &a.Player.State
		if dest, ok := t.data.Travel.Points.Select(s.EndEvents[0]&1 != 0, s.LoginPoint, s.LoginCount >= 1, t.roll); ok && s.WhichType == 1 {
			a.FlyTo = &dest
		}
	case a.Pet != nil:
		owner := t.Entry(a.Owner)
		if owner == nil || owner.Actor.Player == nil {
			return false
		}
		a.Pet.Fields[70] = 0
		t.petChanged(a.Owner, int(owner.Actor.Player.State.DefaultPet), 0x1000000)
		owner.Actor.Player.State.DefaultPet = -1
	default:
		a.ActionFlags |= 1
		if t.Type != 2 && !t.enemyTalk(e, 25, t.data) {
			return false
		}
	}
	a.State = 6
	return true
}

func (t battleTargets) banish(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	targets, ok := t.selectTargets(pos, int(cmd.Target), true)
	if !ok {
		return false
	}
	cost, ok := t.skillCost(a)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|", uint32(cmd.Tech), uint32(cost), pos)) {
		return false
	}
	for _, target := range targets {
		e, d := t.actorAt(target)
		if d == nil || d.State == 5 || !t.available(target) {
			continue
		}
		if target >= 0 && target < 20 {
			t.HitCounts[target]++
		}
		flags := 1
		switch d.TypeState {
		case 2:
			flags = 0x10000001
		case 0:
			rate, valid := t.strikeOption(a, "SR:", 1)
			if !valid {
				return false
			}
			draw, valid := t.draw(0, 99)
			if !valid {
				return false
			}
			if draw < rate {
				if !t.forceExit(e) {
					return false
				}
				flags = 0x80001
			}
		}
		if !t.Output.Append(fmt.Sprintf("d%X|f%X|", target, flags)) {
			return false
		}
	}
	if !t.Output.Append("FF|") {
		return false
	}
	_, ok = t.paySkill(pos)
	return ok
}
