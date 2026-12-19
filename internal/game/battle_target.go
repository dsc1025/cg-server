package game

import "github.com/dsc1025/cg-server/internal/resource"

var targetCross = [10][4]int{
	{0, 5, 1, 2}, {1, 6, 3, 0}, {2, 7, 0, 4}, {3, 8, 1, -1}, {4, 9, 2, -1},
	{5, 0, 6, 7}, {6, 1, 8, 5}, {7, 2, 5, 9}, {8, 3, 6, -1}, {9, 7, 4, -1},
}

type battleTargets struct {
	*BattleRuntime
	data *resource.Data
}

func (b *BattleRuntime) targets(d *resource.Data) battleTargets { return battleTargets{b, d} }

func (t battleTargets) present(pos int, revive bool) bool {
	_, a := t.actorAt(pos)
	if a == nil || a.State == 0 || a.State == 5 {
		return false
	}
	if revive {
		return true
	}
	v, flags := a.view(t.data.Enemies)
	return flags&1 == 0 && v.HP > 0
}

func (t battleTargets) available(pos int) bool {
	_, a := t.actorAt(pos)
	if a == nil {
		return false
	}
	_, flags := a.view(t.data.Enemies)
	return flags&1 == 0
}

func (t battleTargets) countSide(side int) int {
	n := 0
	for i := 0; i < 10; i++ {
		a := &t.Roster[side][i].Actor
		if a.Number < 0 || a.Pet != nil {
			continue
		}
		_, flags := a.view(t.data.Enemies)
		if flags&1 == 0 {
			n++
		}
	}
	return n
}

func (t battleTargets) techAllows(actor int, flag uint32) bool {
	_, a := t.actorAt(actor)
	if a == nil {
		return false
	}
	tech := inputTech(t.data.Skills, a.Commands[0].Tech)
	return tech == nil || uint32(tech.Fields[5])&flag != 0
}

// A missing replacement is -1. A false result means the draw or roster was invalid.
func (t battleTargets) retarget(actor, target int) (int, bool) {
	if target < 0 || target >= 20 {
		return -1, true
	}
	side := target / 10
	friendly := false
	if actor == target {
		if !t.techAllows(actor, 32) {
			return -1, true
		}
		side ^= 1
	} else if actor < 10 && target < 10 || actor > 9 && actor != 50 && target > 9 {
		friendly = true
		if t.countSide(side^1) == 0 {
			return -1, true
		}
		if t.countSide(side) == 1 {
			_, a := t.actorAt(actor)
			if a == nil {
				return -1, true
			}
			if a.Commands[0].Tech != -1 {
				if t.techAllows(actor, 8) {
					return actor, true
				}
				return -1, true
			}
			side ^= 1
		}
	}
	if _, ok := t.draw(1, 10); !ok {
		return -1, false
	}
	count := t.countSide(side)
	if count == 0 || count == 1 && friendly {
		return -1, true
	}
	var candidates [10]int
	n := 0
	for i := 0; i < 10; i++ {
		e := &t.Roster[side][i]
		a := &e.Actor
		if a.Number < 0 || a.State == 5 {
			continue
		}
		_, flags := a.view(t.data.Enemies)
		if flags&1 != 0 {
			continue
		}
		if uint32(e.Fields[0]) >= 10 || uint32(e.Fields[1]) >= 2 {
			return -1, false
		}
		pos := int(e.Fields[0] + 10*e.Fields[1])
		if pos != actor && t.Reachable(actor, pos, t.data.Enemies) {
			candidates[n] = pos
			n++
		}
	}
	if n == 0 {
		return -1, true
	}
	i, ok := t.draw(0, int32(n-1))
	if !ok {
		return -1, false
	}
	return candidates[i], true
}

func (t battleTargets) cross(center int, revive bool) []int {
	var result []int
	for _, offset := range targetCross[center%10] {
		pos := center/10*10 + offset
		if offset >= 0 && t.present(pos, revive) {
			result = append(result, pos)
		}
	}
	return result
}

func (t battleTargets) selectTargets(actor, target int, replace bool) ([]int, bool) {
	return t.expand(actor, target, replace, false)
}

func (t battleTargets) expand(actor, target int, replace, revive bool) ([]int, bool) {
	switch {
	case target == -1:
		return nil, true
	case target < 0 || target > 42:
		return []int{target}, true
	case target < 20:
		if t.present(target, revive) {
			return []int{target}, true
		}
		if revive {
			return nil, true
		}
		pos, ok := t.retarget(actor, target)
		if !ok || !replace || pos < 0 {
			return nil, ok
		}
		return []int{pos}, true
	case target < 40:
		if hits := t.cross(target-20, revive); len(hits) > 0 {
			return hits, true
		}
		pos, ok := t.retarget(actor, target-20)
		if !ok {
			return nil, false
		}
		if pos >= 20 {
			return nil, !revive
		}
		if pos >= 0 {
			return t.cross(pos, revive), true
		}
		// The native cross lookup at center -1 reads four zero slots.
		if t.present(0, revive) {
			return []int{0, 0, 0, 0}, true
		}
		if revive {
			return nil, true
		}
		pos, ok = t.retarget(actor, 19)
		if !ok || !replace || pos < 0 || pos >= 20 {
			return nil, ok
		}
		return t.cross(pos, false), true
	default:
		start, end := 0, 20
		if target == 40 {
			end = 10
		} else if target == 41 {
			start = 10
		}
		var result []int
		for pos := start; pos < end; pos++ {
			if t.present(pos, revive) {
				result = append(result, pos)
			}
		}
		return result, true
	}
}

func (t battleTargets) reviveTargets(actor, target int, positions *[41]int) (int, bool) {
	if target == 42 {
		// The all-side revive loop advances the cursor twice for occupied slots.
		cursor := 0
		for i := 0; i < 20; i++ {
			if t.present(i, true) {
				positions[cursor] = i
				cursor++
			}
			cursor++
		}
		positions[20] = -1
		n := 0
		for n < 20 && positions[n] != -1 {
			n++
		}
		return n, true
	}
	hits, ok := t.expand(actor, target, true, true)
	if !ok {
		return 0, false
	}
	n := copy(positions[:], hits)
	positions[n] = -1
	if target < 20 || target > 42 {
		positions[1] = -1
	}
	return n, true
}
