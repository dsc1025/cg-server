package resource

func (b *Battle) circular(enemy bool, actor int32, r Random) int32 {
	side := b.Side
	if enemy {
		side ^= 1
	}
	members := &b.Members[side]
	count := 0
	eligible := false
	for _, m := range members {
		if m.available() && (!enemy || m.Position != actor) {
			count++
			if m.State != 5 {
				eligible = true
			}
		}
	}
	if count == 0 {
		return -1
	}
	p, n, steps := 0, count, 200
	if enemy {
		p = r(0, 9)
		steps = 100
	} else {
		n = r(10, 20)
	}
	if !eligible || p < 0 || p >= 10 || n < 1 {
		return -1
	}
	for range steps {
		m := members[p]
		if m.available() && m.State != 5 && (!enemy || m.Position != actor) {
			n--
			if n == 0 {
				return m.Position
			}
		}
		p = (p + 1) % 10
	}
	return -1
}
func (b *Battle) Target(k int, actor int32, r Random) int32 {
	if b == nil || b.Side < 0 || b.Side > 1 || r == nil || k < 0 || k > 43 {
		return -1
	}
	switch k {
	case 0:
		return actor
	case 1, 7:
		return b.circular(true, actor, r)
	case 2, 8:
		return b.circular(false, actor, r)
	}
	side := b.Side
	if k == 3 || k == 5 || k >= 9 && k <= 20 && k%2 == 1 || k == 23 || k == 25 || k == 27 || k >= 41 {
		side ^= 1
	}
	var candidates [10]int32
	n := 0
	best := int32(1)
	if k == 5 || k == 6 {
		best = 1000000
	}
	for _, m := range b.Members[side] {
		if !m.available() || k >= 5 && m.HP <= 0 {
			continue
		}
		match := false
		switch {
		case k <= 6:
			if k < 5 && m.HP > best || k >= 5 && m.HP < best {
				best = m.HP
				n = 0
			}
			match = m.HP == best
		case k <= 20:
			match = m.Status[statuses[(k-9)/2]] > 0
		case k <= 22:
			match = m.armed() == (k == 21)
		case k == 23 || k == 24 || k == 33 || k == 42:
			match = m.extra(3, true)
		case k == 25 || k == 26 || k == 34 || k == 43:
			match = m.extra(0, true)
		case k == 27 || k == 28 || k == 41:
			match = m.extra(6, k != 28)
		case k == 29:
			v := uint32(m.Image)
			match = v-100000 < 0xae || v-0x18849 < 0x1f || v-0x188ad < 0x6a || v-0x189c0 < 6
		case k == 30:
			v := uint32(m.Image)
			match = v-0x1879a < 0xae || v-0x1887b < 0x1f || v-0x1892a < 0x6a
		case k <= 32:
			match = m.Kind == 3
		default:
			match = m.Status[statuses[k-35]] < 1
		}
		if match {
			candidates[n] = m.Position
			n++
		}
	}
	i := 0
	if n > 1 {
		i = r(0, n-1)
	}
	if i < 0 || i >= n {
		return -1
	}
	return candidates[i]
}
