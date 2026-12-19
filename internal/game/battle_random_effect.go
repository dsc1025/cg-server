package game

import "fmt"

type randomBattleEffect struct {
	mode, effect          int
	turns, amount, update int32
}

func (t battleTargets) rollEffect(a *BattleActor) (randomBattleEffect, bool) {
	o := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, a.Commands[0].Tech)}
	var result randomBattleEffect
	if o.tech == nil {
		return result, false
	}
	values := [11]int32{0, -1, -1, 0, 0, -1, -1}
	for i, key := range [...]string{"P1:", "O1:", "A1:", "N1:", "P2:", "O2:", "A2:", "N2:", "TU:", "N3:", "N4:"} {
		o.parsed = values[i]
		if !o.read(key, &values[i]) {
			return result, false
		}
	}
	draw, ok := t.draw(0, 99)
	if !ok {
		return result, false
	}
	result.update = values[8]
	offset := 0
	if draw >= values[0] {
		if draw >= values[0]+values[4] {
			result.effect = 14
			return result, true
		}
		offset = 4
	}
	result.mode, result.effect = int(values[offset+1]), int(values[offset+2])
	result.turns, result.amount = values[offset+3], values[9+offset/4]
	return result, true
}

func (t battleTargets) randomConditions(pos, target int, r randomBattleEffect) bool {
	targets, ok := t.selectTargets(pos, target, r.effect != 10)
	if !ok {
		return false
	}
	side := 1
	for _, p := range targets {
		e := t.effectsEntry(p)
		flags := 0
		switch r.effect {
		case 10:
			if t.AtPosition(p) == nil {
				continue
			}
			if t.selection == nil {
				return false
			}
			selectionIndex(t.selection, 100)
			if e == nil || !e.afflicted() {
				continue
			}
			for i := 65; i <= 70; i++ {
				if e.Fields[i] > 0 {
					e.Fields[i] = 0
				}
			}
			flags = 0x80000
		case 6:
			slot := t.rosterSlot(p)
			if slot < 0 || !t.available(p) {
				continue
			}
			entry := &t.Roster[p/10][slot]
			if entry.Fields[44] > 0 {
				continue
			}
			entry.Fields[44], entry.Fields[45] = r.turns, r.amount
			if !t.Output.Append(fmt.Sprintf("%X|", p)) {
				return false
			}
			continue
		case 5:
			if e != nil && !e.afflicted() {
				if p < 10 {
					side = 0
				} else if p != 10 {
					side = 1
				}
				if side == p/10 {
					hit, valid := t.sealTarget(p, r.turns, true)
					if !valid {
						return false
					}
					if hit {
						flags = 0x80000
						t.statusNotice(p, 711, r.turns)
					}
				}
			}
		case 0, 1, 2, 3, 4:
			if e != nil && !e.afflicted() {
				if _, valid := t.draw(0, 99); !valid {
					return false
				}
				e.Fields[65+r.effect] = r.turns
				flags = 0x80000
				if r.effect < 4 {
					t.statusNotice(p, 701+2*int32(r.effect), r.turns)
				}
			}
		default:
			return false
		}
		if !t.Output.Append(fmt.Sprintf("%X|f%X|", p, flags)) {
			return false
		}
	}
	return true
}
