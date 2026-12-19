package game

var magicOrder = [10]int{3, 1, 0, 2, 4, 8, 6, 5, 7, 9}
var sweepOrder = [5][10]int{
	{0, 7, 1, 6, 2, 8, 5, 4, 3, 9},
	{1, 8, 5, 6, 0, 7, 3, 2, 9, 4},
	{2, 6, 9, 0, 7, 4, 5, 1, 3, 8},
	{3, 5, 6, 0, 1, 8, 7, 2, 4, 9},
	{4, 2, 0, 7, 9, 5, 6, 3, 8, 1},
}

func battlePosition(pos int) bool { return pos >= 0 && pos < 20 || pos == 50 || pos == 51 }

func rowBase(pos int) int {
	base := 0
	if pos >= 10 {
		base = 10
	}
	if pos%10 >= 5 {
		base += 5
	}
	return base
}

func (t battleTargets) magicRow(actor, target int) []int {
	base := rowBase(target)
	own := rowBase(actor) + actor%5
	forward := actor < target
	if actor >= 10 && actor <= 14 {
		forward = target < 16 && actor < target
	} else if actor >= 15 && actor < 20 && target >= 10 && target <= 14 {
		forward = true
	}
	var hits []int
	for i := 0; i < 5; i++ {
		j := i
		if !forward {
			j = 4 - i
		}
		pos := base + magicOrder[j]
		if !t.available(pos) {
			continue
		}
		if pos == own {
			return nil
		}
		hits = append(hits, pos)
	}
	return hits
}

func (t battleTargets) magic(actor, target int) ([]int, bool) {
	_, a := t.actorAt(actor)
	if a == nil {
		return nil, false
	}
	if a.Commands[0].Action == 4002 {
		base := 0
		if actor < 10 || actor == 50 {
			base = 10
		}
		var hits []int
		for _, i := range magicOrder {
			if t.available(base + i) {
				hits = append(hits, base+i)
			}
		}
		return hits, true
	}
	if hits := t.magicRow(actor, target); len(hits) > 0 {
		return hits, true
	}
	other := 0
	if actor < 10 {
		other = 10
	}
	replacement, ok := t.retarget(actor, other)
	if !ok {
		return nil, false
	}
	return t.magicRow(actor, replacement), true
}

func (t battleTargets) column(actor, target int) ([]int, int) {
	if !battlePosition(actor) || target != -1 && !battlePosition(target) {
		return nil, -2
	}
	pair := target + 5
	if target%10 >= 5 {
		pair = target - 5
	}
	if !t.available(target) {
		if !t.available(pair) {
			return []int{target}, -1
		}
		if pair == actor {
			return nil, -1
		}
		return []int{pair}, 1
	}
	var hits []int
	if target != actor {
		hits = append(hits, target)
	}
	if pair != actor && t.available(pair) {
		hits = append(hits, pair)
	}
	return hits, 1
}

// Status 2 preserves the original attack list, 1 replaces it, -1 skips and -2 fails.
func (t battleTargets) weather(actor, target, weapon, count int) ([]int, int) {
	switch weapon {
	case 4:
		if count < 1 || count > 40 {
			return nil, -2
		}
		hits, _ := t.repeat(target, count, false)
		return hits, 1
	case 5:
		hits, status := t.column(actor, target)
		if status != -1 {
			return hits, status
		}
		first := -1
		if len(hits) > 0 {
			first = hits[0]
		}
		replacement, ok := t.retarget(actor, first)
		if !ok {
			return nil, -2
		}
		return t.column(actor, replacement)
	case 6:
		hits, ok := t.magic(actor, target)
		if !ok {
			return nil, -2
		}
		return hits, 1
	default:
		return nil, 2
	}
}

func (t battleTargets) sweep(actor, target, limit int, arc bool) ([]int, bool) {
	if !battlePosition(actor) || !battlePosition(target) || t.selection == nil {
		return nil, false
	}
	t.selection()
	base := 0
	if target >= 10 {
		base = 10
	}
	own := rowBase(actor) + actor%5
	var hits []int
	for i, offset := range sweepOrder[target%5] {
		if target%10 >= 5 {
			offset = (offset + 5) % 10
		}
		pos := base + offset
		if pos != own && t.available(pos) {
			hits = append(hits, pos)
			if len(hits) == limit {
				break
			}
		}
		if arc && i >= 5 && len(hits) > 0 {
			break
		}
	}
	return hits, true
}

func (t battleTargets) collateral(actor, side, index int) int {
	if !battlePosition(actor) || uint(side) > 1 || uint(index) >= 5 {
		return -2
	}
	pos := side*10 + rowBase(actor)%10 + magicOrder[index]
	if pos == actor || !t.available(pos) {
		return -1
	}
	_, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	if v.HP < 1 {
		return -1
	}
	return pos
}
