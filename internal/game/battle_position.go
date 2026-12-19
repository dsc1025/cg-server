package game

import "fmt"

func (b *BattleRuntime) rosterSlot(pos int) int {
	if pos < 0 || pos >= 20 {
		return -1
	}
	e := b.AtPosition(pos)
	if e == nil {
		return -1
	}
	for i := 0; i < 10; i++ {
		if &b.Roster[pos/10][i] == e {
			return i
		}
	}
	return -1
}

func (t battleTargets) randomPositions(actor, target int) (int, bool) {
	_, caster := t.actorAt(actor)
	if caster == nil || caster.Commands[0].Action != 66 {
		return 0, true
	}
	hits, ok := t.selectTargets(actor, target, true)
	if !ok || len(hits) == 0 {
		return 0, ok
	}
	owner := t.rosterSlot(actor)
	if owner < 0 {
		return 0, false
	}
	var plan [10]int
	for i := range plan {
		plan[i] = -1
	}
	for _, pos := range hits {
		slot := t.rosterSlot(pos)
		if slot < 0 || !t.available(pos) {
			continue
		}
		e, a := t.actorAt(pos)
		if a.Pet != nil && e.Actor.Mount == nil {
			continue
		}
		if a.Player != nil && slot == owner-5 {
			plan[slot] = actor
			continue
		}
		if t.Type != 2 && e.Actor.Enemy.Kind == 2 && plan[(slot+5)%10] >= 0 {
			continue
		}
		plan[slot] = pos
	}
	count := 0
	for _, pos := range plan {
		e := t.AtPosition(pos)
		if e == nil {
			continue
		}
		if !t.moveRows(pos, false, true) || !t.Output.Append(fmt.Sprintf("%X|", pos)) {
			return count, false
		}
		count++
	}
	return count, true
}
