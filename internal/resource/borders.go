package resource

import "strings"

type Borders struct {
	Candidates   map[[3]int][]int
	Classes      map[int][4]int
	Overrides    map[[2]int][4]int32
	Special      []string
	specialRules []borderSpecial
}

func class(c byte) int {
	switch {
	case c >= 'A' && c <= 'Z':
		return int(c-'A') + 1
	case c >= 'a' && c <= 'z':
		return int(c-'a') + 27
	}
	return 0
}
func parseBorders(raw string) Borders {
	b := Borders{Candidates: map[[3]int][]int{}, Classes: map[int][4]int{}, Overrides: map[[2]int][4]int32{}}
	add := func(x, y, p, n int) {
		k := [3]int{x, y, p}
		b.Candidates[k] = append(b.Candidates[k], n)
	}
	lines(raw, func(s string) {
		if strings.HasPrefix(s, "@") && len(b.Special) < 200 && len(s) < 255 {
			b.Special = append(b.Special, s)
			b.specialRules = append(b.specialRules, parseBorderSpecial(s))
			return
		}
		if len(s) < 4 || s[0] != '[' || s[3] != ']' {
			return
		}
		a, z := class(s[1]), class(s[2])
		if a == 0 || z == 0 {
			return
		}
		for i := range 13 {
			delete(b.Candidates, [3]int{a, z, i})
		}
		s = s[4:]
		if p := strings.IndexAny(s, "#;$"); p >= 0 {
			if s[p] == '$' {
				v := [4]int32{-1, -1, -1, -1}
				columns(strings.Split(s[p+1:], ","), v[:])
				if p+1 < len(s) {
					b.Overrides[[2]int{a, z}] = v
				}
				v[0], v[1] = v[1], v[0]
				b.Overrides[[2]int{z, a}] = v
			}
			s = s[:p]
		}
		for _, val := range strings.Split(s, ",")[1:] {
			n := int(decimal(val))
			if n < 0 || n > 65535 || a != z && n > 65524 {
				continue
			}
			if a == z {
				add(a, z, 12, n)
				b.Classes[n] = [4]int{a, a, a, a}
				continue
			}
			for i, rev := range [...]int{10, 5, 11, 7, 8, 1, 9, 3, 4, 6, 0, 2} {
				add(a, z, i, n+i)
				add(z, a, rev, n+i)
				v := [4]int{z, z, z, z}
				for j, on := range [4]bool{i < 5 || i == 9, i < 3 || i >= 6 && i <= 8, 0x8f1&(1<<i) != 0, 0x47c&(1<<i) != 0} {
					if on {
						v[j] = a
					}
				}
				b.Classes[n+i] = v
			}
		}
	})
	return b
}
func (b Borders) Choose(a, z, p, original int, r Random) (int, bool) {
	if r == nil || a < 1 || a > 52 || z < 1 || z > 52 || p < 0 || p >= 13 {
		return 0, false
	}
	v := b.Candidates[[3]int{a, z, p}]
	end := min(50, len(v)) - 1
	if end < 0 {
		end = 49
	}
	i := 0
	if end > 0 {
		i = r(0, end)
	}
	if i < 0 || i > end {
		return 0, false
	}
	if len(v) == 0 || v[i] == 0 {
		return original, true
	}
	return v[i], true
}
