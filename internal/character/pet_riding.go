package character

func (p *Pet) RidingStatus(owner *Status, rate int32) Status {
	v := p.BeforeInjury
	fraction := float32(rate) / 100
	add := func(n, base int32, multiplier float32) int32 {
		product := float32(float32(base) * multiplier)
		return trunc(float64(float32(n) + product))
	}
	for i, n := range owner.Values {
		switch i {
		case 0, 1:
			v.Values[i] += n
		case 2, 3:
			v.Values[i] = add(v.Values[i], n, fraction)
		case 4:
			if n > 0 {
				v.Values[i] = add(v.Values[i], n, fraction)
			}
		case 5, 6:
			if n > 100 {
				v.Values[i] = add(v.Values[i], n-100, fraction)
			}
		}
	}
	for i := 3; i <= 6; i++ {
		v.Modifiers[i] = add(v.Modifiers[i], owner.Modifiers[i], 0.5)
	}
	v.Values[6] = max(0, v.Values[6])
	v.injury(p.Fields[38])
	return v
}
