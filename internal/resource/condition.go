package resource

type Random func(int, int) int
type AISelf struct{ HP, MaxHP, FP, MaxFP int32 }
type Member struct {
	Valid, Active, Extended                                       bool
	Flags, WeaponFlags                                            uint32
	HP, MaxHP, Kind, Position, Action, Tech, Weapon, State, Image int32
	Status                                                        [6]int32
	Extra                                                         [7]int32
}
type Battle struct {
	Members           [2][10]Member
	Side              int
	Round, Blocks     int32
	Counters, Markers [2]int32
	Time, Flags       uint32
}

var statuses = [6]int{0, 4, 2, 1, 3, 5}

func (m Member) available() bool { return m.Valid && m.Active && m.Flags&1 == 0 }
func (m Member) armed() bool {
	return m.Kind == 1 && m.Action == 38 && uint32(m.Tech)-200200 <= 10 || uint32(m.Weapon)-4 <= 2 || m.WeaponFlags&0x70 != 0
}
func (m Member) extra(i int, absent bool) bool {
	if i == 6 {
		return (m.Extended && m.Extra[6] > 0) != absent
	}
	return m.Extended && (m.Extra[i] > 0 || m.Extra[i+1] > 0 || m.Extra[i+2] > 0) != absent
}
func roll(r Random, n int32) int {
	v := r(0, 99)
	if v < 0 || v > 99 {
		return -1
	}
	if int32(v) <= n {
		return 1
	}
	return 0
}
func (b *Battle) Condition(k int, s AISelf, r Random) int {
	if r == nil || b == nil || b.Side < 0 || b.Side > 1 || k < 0 || k > 94 {
		return -1
	}
	own, other := b.Side, b.Side^1
	count := func(side int, filter func(Member) bool) int {
		n := 0
		for _, m := range b.Members[side] {
			if m.available() && m.HP > 0 && (filter == nil || filter(m)) {
				n++
			}
		}
		return n
	}
	low := func(side int, rate float32) int {
		return count(side, func(m Member) bool { return float32(m.HP) < float32(m.MaxHP)*rate })
	}
	status := func(side, i int, absent bool) bool {
		return count(side, func(m Member) bool { return (m.Status[statuses[i]] > 0) != absent }) > 0
	}
	kind := func(n int32) int { return count(own, func(m Member) bool { return m.Kind == n }) }
	hp, maxHP, fp, maxFP := float64(s.HP), float64(s.MaxHP), float64(s.FP), float64(s.MaxFP)
	round := b.Round + 1
	ok := false
	switch {
	case k == 0 || k == 28:
		ok = true
	case k <= 3:
		return roll(r, int32(100-25*k))
	case k <= 10:
		ok = [7]bool{hp == maxHP, hp >= maxHP*.75, hp >= maxHP*.5, hp < maxHP*.5, hp < maxHP*.25, fp >= maxFP*.5, fp < maxFP*.5}[k-4]
	case k <= 12:
		ok = low(other, [2]float32{.5, .25}[k-11]) > 0
	case k <= 18:
		ok = status(other, k-13, false)
	case k <= 27:
		x, y := count(own, nil), count(other, nil)
		ok = [9]bool{x == y, y > x, y < x, y == 10, y > 7, y > 4, y < 5, y < 4, y < 2}[k-19]
	case k <= 30:
		ok = (b.Counters[own] <= b.Counters[other]) == (k == 29)
	case k <= 33:
		ok = count(own, nil) > low(own, [3]float32{1, .75, .5}[k-31])
	case k <= 35:
		ok = low(own, [2]float32{.5, .25}[k-34]) > 0
	case k <= 37:
		ok = (count(own, Member.armed) > 0) == (k == 36)
	case k <= 49:
		ok = status(own, (k-38)/2, k%2 != 0)
	case k <= 54:
		ok = count(own, func(m Member) bool { return m.Extended && m.extra([5]int{6, 3, 3, 0, 0}[k-50], k == 52 || k == 54) }) > 0
	case k == 55:
		ok = round&1 == 0
	case k == 56:
		ok = round%2 == 1
	case k == 57 || k == 87 || k == 88:
		div := int32(3)
		if k > 57 {
			div = int32(k - 83)
		}
		ok = round >= div && round%div == 0
	case k <= 59:
		tick := (b.Time + 0xc517fa19) % 0x278d00 % 0x34bc0 % 0x1c20
		if k == 58 {
			ok = (0xf8007f>>(tick/300))&1 == 0 && tick > 0x4af && tick < 0x12c0
		} else {
			ok = tick/300-0x13 < 5 || tick < 0x4b0
		}
	case k <= 61:
		ok = (kind(3) > 0) == (k == 60)
	case k <= 81:
		for _, m := range b.Members[other] {
			if m.Valid && m.Active && m.Position == int32(10+(k-62)%10) {
				ok = true
				break
			}
		}
		if k >= 72 {
			ok = !ok
		}
	case k <= 86:
		n := kind(1)
		ok = [5]bool{n == 1, n > 1, n > 2, n > 3, n == 5}[k-82]
	case k == 89:
		ok = b.Round == 0
	case k <= 92:
		ok = fp < maxFP*[3]float64{.25, .15, .05}[k-90]
	default:
		ok = (b.Markers[other] != 0) == (k == 93)
	}
	if ok {
		return 1
	}
	return 0
}
