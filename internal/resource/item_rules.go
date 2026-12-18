package resource

import (
	"cmp"
	"slices"
)

type GeneRates [][2]int32

func geneRates(raw string) GeneRates {
	var rates GeneRates
	rows(raw, 1024, func(f []string) {
		if len(f) >= 2 {
			rates = append(rates, [2]int32{decimal(f[0]), decimal(f[1])})
		}
	})
	slices.SortStableFunc(rates, func(a, b [2]int32) int { return cmp.Compare(b[0], a[0]) })
	return rates
}
func (g GeneRates) Wait(current, capacity int32) int32 {
	percent := float32(50)
	if capacity > 0 {
		percent = float32(current) / float32(capacity) * 100
	}
	for _, r := range g {
		if float32(r[0]) <= percent {
			return r[1]
		}
	}
	return 60
}

type RSS map[int32][32]int32

func parseRSS(raw string) RSS {
	t := RSS{}
	var r [32]int32
	rows(raw, 256, func(f []string) {
		columns(f, r[:])
		if len(f) < 32 {
			return
		}
		if _, ok := t[r[0]]; !ok {
			t[r[0]] = r
		}
		r = [32]int32{}
	})
	return t
}
func (t RSS) Resistance(resistance, level int32, random Random) (int32, bool) {
	if resistance < 1 || resistance > 999999 || level < 0 || level >= 10 {
		return 0, true
	}
	band := min((resistance-1)/16, 19)
	return t.Choose(min(19+band-2*level, 20), random)
}
func (t RSS) Choose(id int32, random Random) (int32, bool) {
	r, ok := t[id]
	if !ok {
		return 0, true
	}
	if random == nil {
		return 0, false
	}
	lo, hi := min(1, int(r[31])), max(1, int(r[31]))
	draw := random(lo, hi)
	if draw < lo || draw > hi {
		return 0, false
	}
	var total int32
	for i, w := range r[16:31] {
		next := total + w
		if total < int32(draw) && int32(draw) <= next {
			return r[1+i], true
		}
		total = next
	}
	return 0, true
}

type ItemTimer struct{ State, Deadline int32 }

func (t *ItemTimer) Start(c *Crafting, id int32, now uint32) {
	if t.State == 2 {
		t.State = 1
		t.Deadline = int32(now + uint32(c.Minutes(id))*60)
	}
}
func (t ItemTimer) Expired(now int32) bool { return t.State == 1 && t.Deadline < now }
