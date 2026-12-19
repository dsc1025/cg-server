package game

func (t battleTargets) positionOf(number int) int {
	if number < 0 {
		return -1
	}
	for side := range t.Roster {
		for slot := range t.Roster[side] {
			e := &t.Roster[side][slot]
			if e.Actor.Number != number && (e.Actor.Mount == nil || e.Actor.Mount.Number != number) {
				continue
			}
			if slot == 10 {
				return 50 + side
			}
			return side*10 + int(e.Fields[0])
		}
	}
	return -1
}

func (t battleTargets) effectsEntry(pos int) *BattleEntry {
	e := t.AtPosition(pos)
	if e == nil || e.Actor.Mount == nil {
		return e
	}
	return &t.Roster[pos/10][t.rosterSlot(pos)%5+5]
}

func (t battleTargets) confusion(pos int, a *BattleActor) (bool, bool) {
	e := t.effectsEntry(pos)
	if e == nil || e.Fields[69] < 1 {
		return true, true
	}
	var draw int
	if t.selection != nil {
		draw = selectionIndex(t.selection, 100)
	} else {
		n, ok := t.draw(0, 99)
		if !ok {
			return false, false
		}
		draw = int(n)
	}
	if draw < 20 {
		return true, true
	}
	cmd := &a.Commands[0]
	cmd.Tech = 0
	switch {
	case draw < 30:
		cmd.Action = 0
	case draw < 40:
		cmd.Action = 2
	case draw < 50:
		cmd.Action = 1
	default:
		n, valid := t.draw(0, 19)
		if !valid {
			return false, false
		}
		cmd.Action, cmd.Target = 4, n
		target, ok := t.retarget(pos, int(n))
		if !ok {
			return false, false
		}
		cmd.Target = int32(target)
		a.ActionFlags |= 0x8000
	}
	return false, true
}

func ignoresRange(action int32) bool {
	switch action {
	case 18, 24, 46, 47, 48, 73, 77, 79, 2509, 4000:
		return true
	}
	return false
}

func (t battleTargets) prepareTarget(pos, side int, e *BattleEntry, a *BattleActor) bool {
	unchanged, ok := t.confusion(pos, a)
	if !ok {
		return false
	}
	cmd := &a.Commands[0]
	if unchanged && e.Fields[50] > 0 {
		e.Fields[53] = 0
		e.Fields[50]--
		roll, ok := t.draw(0, 9999)
		if !ok {
			return false
		}
		if roll < e.Fields[51] {
			target := t.positionOf(int(e.Fields[49]))
			if !t.present(target, false) {
				clear(e.Fields[49:53])
			} else if t.Reachable(pos, target, t.data.Enemies) || ignoresRange(cmd.Action) {
				switch {
				case cmd.Target < 0, cmd.Target < 20 && side != int(cmd.Target)/10:
					cmd.Target = int32(target)
				case cmd.Target >= 20 && cmd.Target < 40 && side != int(cmd.Target-20)/10:
					cmd.Target = int32(target + 20)
				}
				e.Fields[53] = 1
			}
		}
	}
	current := t.effectsEntry(pos)
	if current == nil || current.Fields[58] == 0 {
		return true
	}
	first := int32(side * 10)
	for {
		n, ok := t.draw(first, first+9)
		if !ok {
			return false
		}
		if int(n) != pos {
			cmd.Action, cmd.Target, cmd.Tech = 4, n, 0
			break
		}
	}
	target, ok := t.retarget(pos, int(cmd.Target))
	if !ok {
		return false
	}
	cmd.Target = int32(target)
	current.Fields[58] = 0
	draw, ok := t.draw(0, 99)
	if !ok {
		return false
	}
	if draw < 50 {
		if dest := t.effectsEntry(target); dest != nil {
			dest.Fields[58] = 1
		}
	}
	return true
}
