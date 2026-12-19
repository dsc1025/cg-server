package resource

import (
	"math"
	"strconv"
	"strings"

	"github.com/dsc1025/cg-server/internal/random"
)

type borderSpecial struct {
	members map[int]bool
	values  []int
}

func parseBorderSpecial(line string) borderSpecial {
	rule := borderSpecial{members: map[int]bool{}}
	for _, token := range strings.Split(line+",", ",")[1:] {
		v := int(decimal(token))
		if len(rule.values) < 20 {
			rule.values = append(rule.values, v)
		}
		if strconv.Itoa(v) == token {
			for i := range 15 {
				rule.members[v+i] = true
			}
		}
	}
	return rule
}

func (b Borders) pattern(n [9]int) (int, int, int) {
	indices := [4][4]int{{0, 1, 3, 4}, {1, 2, 5, 4}, {3, 6, 7, 4}, {5, 7, 8, 4}}
	fields := [4][4]int{{0, 1, 3, 2}, {0, 1, 2, 3}, {0, 3, 2, 1}, {1, 3, 2, 0}}
	var corners [4]int
	for i, row := range indices {
		for j, index := range row {
			corners[i] = max(corners[i], b.Classes[n[index]][fields[i][j]])
		}
	}
	lo := min(corners[0], corners[1], corners[2], corners[3])
	hi := max(corners[0], corners[1], corners[2], corners[3])
	if lo == 0 {
		return 0, 0, -1
	}
	if lo == hi {
		return lo, hi, 12
	}
	mask := 0
	for i, v := range corners {
		if v == hi {
			mask |= 1 << i
		} else if v != lo {
			return 0, 0, -1
		}
	}
	// Bits run from top left to bottom right. Diagonal pairs have no transition.
	pattern := [16]int{-1, 2, 10, 1, 4, 3, -1, 6, 9, -1, 7, 8, 5, 0, 11, -1}[mask]
	switch pattern {
	case 0, 6, 9, 10:
		return hi, lo, pattern
	}
	return lo, hi, pattern
}

func (b Borders) containsCandidate(a, z, value int, patterns ...int) bool {
	needle := strconv.Itoa(value)
	for _, p := range patterns {
		for _, v := range b.Candidates[[3]int{a, z, p}] {
			if strings.Contains(strconv.Itoa(v), needle) {
				return true
			}
		}
	}
	return false
}

func (b Borders) override(n [9]int, a, z, p int) (int, bool) {
	key := [2]int{z, a}
	if p == 6 {
		key = [2]int{a, z}
	}
	o, ok := b.Overrides[key]
	if !ok || o[0] <= 0 {
		return 0, false
	}
	top, left, right, bottom := b.Classes[n[1]], b.Classes[n[3]], b.Classes[n[5]], b.Classes[n[7]]
	switch p {
	case 6:
		match := bottom[3] != a && bottom[3] == right[1] && bottom[3] != bottom[2] && bottom[2] == right[2] && bottom[2] == right[3]
		return int(o[1]), match || n[7] == int(o[3]) && b.containsCandidate(z, a, n[5], 2, 3, 10)
	case 1:
		match := left[3] != a && left[3] == right[2] && left[0] == right[0] && left[3] != left[0] && right[0] == right[1] && right[0] == right[3]
		return int(o[3]), match || n[3] == int(o[1]) && b.containsCandidate(a, z, n[5], 2)
	case 7:
		match := bottom[3] != a && bottom[3] == top[0] && bottom[2] == top[2] && bottom[3] != bottom[2] && bottom[2] == top[1] && bottom[2] == top[3]
		return int(o[2]), match || n[7] == int(o[0]) && b.containsCandidate(a, z, n[1], 6)
	case 11:
		match := left[3] != z && left[3] == top[1] && left[3] != left[0] && left[0] == top[0] && left[0] == top[3]
		return int(o[0]), match || n[1] == int(o[2]) && b.containsCandidate(z, a, n[3], 6, 5, 10)
	}
	return 0, false
}

func (b Borders) transform(n [9]int, r Random) (int, bool) {
	for _, rule := range b.specialRules {
		if !rule.members[n[4]] {
			continue
		}
		mask := 0
		for i, k := range [4]int{1, 3, 5, 7} {
			if rule.members[n[k]] {
				mask |= 1 << i
			}
		}
		upper := len(rule.values) - 3
		selected := 0
		if upper != 0 {
			selected = r(0, upper)
		}
		if selected < min(0, upper) || selected > max(0, upper) {
			return 0, false
		}
		if mask == 0 {
			return n[4], true
		}
		shift := [16]int{0, 7, 9, 4, 8, 2, 1, 13, 6, 0, 3, 10, 5, 11, 12, 14}[mask]
		if selected < 0 || rule.values[selected] > math.MaxInt32-shift {
			return 0, false
		}
		return rule.values[selected] + shift, true
	}
	if b.Classes[n[4]][0] == 0 {
		return n[4], true
	}
	a, z, p := b.pattern(n)
	if p < 0 {
		return n[4], true
	}
	if value, ok := b.override(n, a, z, p); ok {
		return value, true
	}
	return b.Choose(a, z, p, n[4], r)
}

func (b Borders) autotiles(m *Map, mt *random.MT, groundOnly bool) bool {
	if mt == nil || m.Width < 1 || m.Height < 1 || len(m.Tiles) != m.Width*m.Height || len(m.Objects) != len(m.Tiles) {
		return false
	}
	roll := func(a, b int) int { return int(mt.Between(int32(a), int32(b))) }
	for pass, layer := range [][]uint16{m.Tiles, m.Objects} {
		if pass == 1 && groundOnly {
			break
		}
		for y := 1; y < m.Height-1; y++ {
			for x := 1; x < m.Width-1; x++ {
				i := y*m.Width + x
				var n [9]int
				for j := range n {
					n[j] = int(layer[i+(j/3-1)*m.Width+j%3-1])
				}
				v, ok := b.transform(n, roll)
				if !ok {
					return false
				}
				switch {
				case v >= 1001 && v <= 9999 || v >= 220000 && v <= 229999:
					m.Tiles[i] = uint16(v)
					if pass == 1 {
						m.Objects[i] = 0
					}
				case v >= 10000 && v <= 19999 || pass == 1 && v >= 230000 && v <= 239999:
					m.Objects[i] = uint16(v)
				}
			}
		}
	}
	return true
}
