package resource

import "fmt"

type Formation struct {
	Available bool
	Count     int
	Enemies   [16]int
	Positions [10]int
}
type candidate struct {
	index             int
	weight, mandatory int32
	once              bool
}

func bounded(r Random, a, b int32) (int32, bool) {
	if a == b {
		return a, true
	}
	if a > b {
		a, b = b, a
	}
	v := r(int(a), int(b))
	return int32(v), v >= int(a) && v <= int(b)
}
func weighted(weights []int32, r Random) (int, bool) {
	var total int32
	for _, w := range weights {
		total += w
	}
	draw, ok := bounded(r, 0, total-1)
	if !ok {
		return 0, false
	}
	var sum int32
	for i, w := range weights[:len(weights)-1] {
		sum += w
		if w != 0 && draw < sum {
			return i, true
		}
	}
	return len(weights) - 1, true
}
func (e *Enemies) selectGroup(enc Encounter, has func(int32) bool, r Random) (*EnemyGroup, bool) {
	var choices []*EnemyGroup
	var weights []int32
	for i, id := range enc[14:24] {
		if id == -1 {
			continue
		}
		for j := range e.Groups {
			g := &e.Groups[j]
			if g.Fields[0] != id {
				continue
			}
			req, ban := g.Fields[1], g.Fields[2]
			if (req == -1 || has(req)) && (ban == -1 || !has(ban)) {
				choices = append(choices, g)
				weights = append(weights, enc[24+i])
			}
			break
		}
	}
	if len(choices) == 0 {
		return nil, true
	}
	i, ok := weighted(weights, r)
	return choices[i], ok
}
func (e *Enemies) row(index int) int32 {
	b := e.Enemies[index].Base
	if b < 0 || b >= len(e.Bases) {
		return -1
	}
	return e.Bases[b].Fields[31]
}
func (e *Enemies) Formation(enc Encounter, has func(int32) bool, r Random, positions [10]int) (Formation, bool) {
	var f Formation
	f.Positions = positions
	for i := range f.Enemies {
		f.Enemies[i] = -1
	}
	if enc[10] < 1 || enc[10] > 10 || has == nil || r == nil {
		return f, false
	}
	g, ok := e.selectGroup(enc, has, r)
	if !ok || g == nil {
		return f, ok
	}
	var list []candidate
	var weights []int32
	var minimum, maximum, mandatory int32
	for i, index := range g.Enemies {
		if index == -1 {
			continue
		}
		if index < 0 || index >= len(e.Enemies) {
			return Formation{}, false
		}
		fields := e.Enemies[index].Fields
		c := candidate{index: index, weight: g.Fields[13+i], once: fields[41] == 1}
		if c.once || g.Fields[23+i] == 1 {
			c.mandatory = fields[4]
			minimum += fields[4]
			mandatory += max(0, fields[4])
		}
		maximum += fields[5]
		list = append(list, c)
		weights = append(weights, c.weight)
	}
	if len(list) == 0 {
		return f, true
	}
	f.Available = true
	if g.Names[1] == "" {
		f.Positions[0] = -1
	} else {
		p := &f.Positions
		fmt.Sscanf(g.Names[1], "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &p[0], &p[1], &p[2], &p[3], &p[4], &p[5], &p[6], &p[7], &p[8], &p[9])
	}
	desired, ok := bounded(r, max(1, minimum), min(maximum, enc[10]))
	if !ok || desired > 16 {
		return Formation{}, false
	}
	constrained := 0
	for attempt := 0; attempt < 100 && f.Count < int(desired); attempt++ {
		selected := -1
		for i := range list {
			if list[i].once {
				list[i].once = false
				selected = i
				break
			}
		}
		if selected < 0 && mandatory != 0 {
			for i := range list {
				if list[i].mandatory > 0 {
					list[i].mandatory--
					mandatory--
					selected = i
					break
				}
			}
		}
		if selected < 0 {
			selected, ok = weighted(weights, r)
			if !ok {
				return Formation{}, false
			}
		}
		index := list[selected].index
		var matches, used int32
		for _, c := range list {
			if c.index == index {
				matches++
			}
		}
		for _, prev := range f.Enemies[:f.Count] {
			if prev == index {
				used++
			}
		}
		b := e.Enemies[index].Base
		if used >= matches*e.Enemies[index].Fields[5] || b < 0 || b >= len(e.Bases) {
			continue
		}
		if e.row(index) == 1 {
			if constrained >= 5 {
				desired--
				continue
			}
			if f.Count >= 5 {
				slot := 0
				for slot < 5 && e.row(f.Enemies[slot]) != 0 {
					slot++
				}
				if slot == 5 {
					continue
				}
				index, f.Enemies[slot] = f.Enemies[slot], index
			}
			constrained++
		}
		f.Enemies[f.Count] = index
		f.Count++
	}
	if f.Count == 0 {
		return f, true
	}
	for _, p := range f.Positions {
		if p >= 0 && p < 10 {
			return f, true
		}
	}
	if !f.DrawPositions(r) {
		return Formation{}, false
	}
	return f, true
}

func (f *Formation) DrawPositions(r Random) bool {
	if r == nil {
		return false
	}
	pattern := r(0, 2)
	if pattern < 0 || pattern > 2 {
		return false
	}
	if f.Positions[0] == -1 {
		f.Positions = [3][10]int{{0, 5, 1, 2, 6, 7, 3, 4, 8, 9}, {5, 1, 2, 9, 8, 3, 4, 7, 6, 0}, {9, 8, 7, 6, 5, 4, 3, 2, 1, 0}}[pattern]
		for range 10 {
			a := r(0, 9)
			if a < 0 || a > 9 {
				return false
			}
			b := r(0, 9)
			if b < 0 || b > 9 {
				return false
			}
			f.Positions[a], f.Positions[b] = f.Positions[b], f.Positions[a]
		}
	}
	return true
}
