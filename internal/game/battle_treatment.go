package game

import "fmt"

func (t battleTargets) chargeFever(pos, mode int, a *BattleActor) bool {
	cost, ok := t.treatment(damageActor{typeState: 1, treatment: a.Treatment}, t.data.Progression.Battle, mode)
	if !ok {
		return false
	}
	if a.Player != nil {
		t.fever(a)
		if consume := t.notices.ConsumeFever; consume != nil {
			if !consume(a.Number, t.Now, cost) {
				return false
			}
		} else {
			s := &a.Player.State
			s.FeverHaveTime = max(0, s.FeverHaveTime-cost)
		}
	}
	return t.Output.Append(fmt.Sprintf("BST|a%X|t%X|", pos, uint32(cost)))
}

func (t battleTargets) toggleTreatment(pos int, a *BattleActor, enable bool) bool {
	if a.Player == nil || a.Player.State.WhichType != 1 || (a.TypeState != 0) == enable || enable && a.Player.State.FeverHaveTime < 1 {
		return true
	}
	if uint(pos) >= 20 {
		return false
	}
	t.HitCounts[pos] = 0
	if !enable {
		a.TypeState = 0
		v, _ := a.view(t.data.Enemies)
		return t.Output.Append(fmt.Sprintf("REB|a%X|f0|g%X|", pos, uint32(v.Image)))
	}
	a.TypeState = 2
	v, _ := a.view(t.data.Enemies)
	return t.Output.Append(fmt.Sprintf("REB|a%X|f80000|g%X|a%X|", pos, uint32(v.Image), uint32(a.TreatedElement))) && t.chargeFever(pos, 0, a)
}

func (t battleTargets) finishTreatment(pos int, action int32) bool {
	switch action {
	case 0, 1, 2, 3, 6, 7, 9, 11, 14, 46, 47, 81, 2504, 3000:
	default:
		if _, a := t.actorAt(pos); a != nil && a.TypeState != 0 && !t.chargeFever(pos, 8, a) {
			return false
		}
	}
	for p, hits := range t.HitCounts {
		if hits == 0 {
			continue
		}
		t.PositionCounts[p]++
		if _, a := t.actorAt(p); a != nil && a.TypeState == 1 && !t.chargeFever(p, 10, a) {
			return false
		}
	}
	return true
}

func (t battleTargets) endTreatments() (bool, bool) {
	disabled := false
	for side, kind := range t.SideKind {
		if kind != 0 {
			continue
		}
		for slot := 0; slot < 10; slot++ {
			a := &t.Roster[side][slot].Actor
			if a.copyTurns > 0 && !t.tickSubstitute(a) {
				return false, false
			}
			if a.Player == nil || a.TypeState == 0 {
				continue
			}
			pos := t.positionOf(a.Number)
			if uint(pos) >= 20 {
				return false, false
			}
			t.fever(a)
			if a.Player.State.FeverHaveTime < 1 && a.TypeState != 2 {
				t.PositionCounts[pos] = 0
			}
			a.TypeState = 1
			if t.PositionCounts[pos] == 0 {
				if !t.toggleTreatment(pos, a, false) {
					return false, false
				}
				disabled = true
			}
		}
	}
	return disabled, true
}
