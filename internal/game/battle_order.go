package game

type BattleAction struct {
	Number, Side, Position, Combination int
	Speed                               int32
	SideFlags                           uint32
	Secondary, RowChanged               bool
}

// The original CRT sort changes equal-speed order, including in small groups.
func sortBattleActions(a []BattleAction) {
	last := len(a) - 1
	compare := func(i, j int) int32 { return a[j].Speed - a[i].Speed }
	swap := func(i, j int) { a[i], a[j] = a[j], a[i] }
	if last < 8 {
		for ; last > 0; last-- {
			slowest := 0
			for i := 1; i <= last; i++ {
				if compare(i, slowest) > 0 {
					slowest = i
				}
			}
			swap(slowest, last)
		}
		return
	}
	pivot := len(a) / 2
	if compare(0, pivot) > 0 {
		swap(0, pivot)
	}
	if compare(0, last) > 0 {
		swap(0, last)
	}
	if compare(pivot, last) > 0 {
		swap(pivot, last)
	}
	lower, upper := 0, last
	for {
		lower++
		for lower <= last && (lower == pivot || compare(lower, pivot) <= 0) {
			lower++
		}
		upper--
		for upper > pivot && compare(upper, pivot) > 0 {
			upper--
		}
		if upper < lower {
			break
		}
		swap(lower, upper)
		if pivot == upper {
			pivot = lower
		}
	}
	for upper > 0 && compare(upper, pivot) == 0 {
		upper--
	}
	sortBattleActions(a[:upper+1])
	sortBattleActions(a[lower:])
}

func (b *BattleRuntime) SortOrder() bool {
	if b.roll == nil || len(b.Order) > 42 {
		return false
	}
	b.ResetWorkspace()
	sortBattleActions(b.Order)
	return true
}
