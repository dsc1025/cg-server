package character

import (
	"cmp"
	"slices"
	"strings"
)

func backpackGroup(i *Item) int32 {
	f := &i.Fields
	switch {
	case f[63] == 0:
		return 13
	case f[3] == 43:
		return 0
	case f[3] == 40:
		return 1
	case f[3] == 23:
		return 2
	case f[0] >= 16000 && f[0] <= 16002:
		return 3 + f[0] - 16000
	case f[53] == 1:
		return 6
	case f[0] >= 18310 && f[0] <= 18313:
		return 8 + f[0] - 18310
	case strings.HasPrefix(i.Text[1], "魔石"):
		return 12
	default:
		return 7
	}
}

func PackBackpack(bag []*Item) {
	next := 0
	for n, item := range bag {
		if item == nil {
			continue
		}
		f := &item.Fields
		if f[10] > 1 && f[9] > 0 && f[9] < f[10] {
			for j := n + 1; j < len(bag); j++ {
				other := bag[j]
				if other == nil || other.Fields[0] != f[0] || other.Fields[65] != f[65] || other.Fields[9] <= 0 {
					continue
				}
				take := min(other.Fields[9], f[10]-f[9])
				other.Fields[9] -= take
				f[9] += take
				if other.Fields[9] == 0 {
					bag[j] = nil
				}
				if f[9] == f[10] {
					break
				}
			}
		}
		bag[next] = item
		next++
	}
	clear(bag[next:])
	slices.SortStableFunc(bag[:next], func(a, b *Item) int {
		x, y := backpackGroup(a), backpackGroup(b)
		if x != y || x == 13 {
			return cmp.Compare(x, y)
		}
		return cmp.Compare(a.Fields[0], b.Fields[0])
	})
}
