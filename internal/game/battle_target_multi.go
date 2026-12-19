package game

func (t battleTargets) candidates(side int) []int {
	var result []int
	for pos := side * 10; pos < side*10+10; pos++ {
		if t.available(pos) {
			result = append(result, pos)
		}
	}
	return result
}

func (t battleTargets) repeat(target, count int, randomize bool) ([]int, bool) {
	if count < 0 {
		return nil, false
	}
	count = min(40, count)
	if count == 0 {
		return nil, true
	}
	result := make([]int, count)
	result[0] = target
	var candidates []int
	if randomize && count > 1 {
		side := 0
		if target >= 10 {
			side = 1
		}
		candidates = t.candidates(side)
		if len(candidates) == 0 {
			return nil, false
		}
	}
	for i := 1; i < count; i++ {
		result[i] = target
		if randomize {
			index, ok := t.draw(0, int32(len(candidates)-1))
			if !ok {
				return nil, false
			}
			result[i] = candidates[index]
		}
	}
	return result, true
}

func (t battleTargets) combo(actor, target, count int) ([]int, bool) {
	_, a := t.actorAt(actor)
	if a == nil || a.Commands[0].Action != 24 {
		return nil, false
	}
	hits, ok := t.repeat(target, count, true)
	if !ok {
		return nil, false
	}
	return t.spreadHits(target, hits)
}

func (t battleTargets) spreadHits(target int, hits []int) ([]int, bool) {
	if len(hits) < 2 {
		return hits, true
	}
	side := 0
	if target >= 10 {
		side = 1
	}
	candidates := t.candidates(side)
	if len(candidates) < 2 {
		return hits, true
	}
	for i := 1; i < len(hits); i++ {
		for attempt := 0; attempt < 1000 && hits[i] == hits[i-1]; attempt++ {
			var index int
			if t.selection != nil {
				index = selectionIndex(t.selection, uint32(len(candidates)))
			} else {
				draw, valid := t.draw(0, int32(len(candidates)-1))
				if !valid {
					return nil, false
				}
				index = int(draw)
			}
			hits[i] = candidates[index]
		}
	}
	return hits, true
}

func (t battleTargets) randomEffect(actor, mode, effect int) (int, bool) {
	if actor < 0 || actor >= 20 {
		return -1, false
	}
	side := actor / 10
	switch mode {
	case 0:
		return actor, true
	case 1:
	case 2:
		return 40 + side, true
	case 3:
		side ^= 1
	case 4:
		return 41 - side, true
	case 5:
		return 42, true
	default:
		return -1, true
	}
	var candidates []int
	fallback := -1
	if uint(effect) <= 10 || effect == 12 || effect == 13 {
		for i := 0; i < 10; i++ {
			e := &t.Roster[side][i]
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			v, flags := a.view(t.data.Enemies)
			if flags&1 != 0 || effect == 8 && v.Kind != 3 {
				continue
			}
			pos := side*10 + int(e.Fields[0])
			if effect == 6 && e.Fields[44] > 0 {
				fallback = pos
				continue
			}
			candidates = append(candidates, pos)
		}
	}
	// This callback is invoked even for zero or one candidate.
	index := t.roll(0, len(candidates)-1)
	if len(candidates) == 0 {
		if index == 0 {
			return fallback, true
		}
		return -1, index == -1
	}
	if index < 0 || index >= len(candidates) {
		return -1, false
	}
	return candidates[index], true
}
