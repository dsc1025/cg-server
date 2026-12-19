package character

func (l *Login) SetBattleSubstitute(target *Login) { l.substitute = target }

func (l *Login) BattleImage() int32 {
	if l.substitute != nil {
		return EquipmentImage(l.substitute.State.BaseBaseImageNumber, l.Items)
	}
	return l.State.BaseImageNumber
}

func (s *Status) substituteEquipment(items []*Item, r StatRules) {
	slots := items[:min(8, len(items))]
	apply := func(field int, value, low, high int32) int32 {
		var flat, percent int32
		for _, item := range slots {
			if item == nil || !item.Enabled || item.Fields[65] < 1 {
				continue
			}
			if item.Fields[17] == 0 {
				flat += item.scale(field)
			} else {
				percent += item.scale(field)
			}
		}
		scaled := float64((float64(percent)*.01 + 1) * float64(flat))
		return max(low, min(high, trunc(float64(value)+scaled)))
	}
	for i, low := range [...]int32{0, -100, -100, -100, -100} {
		s.Values[i+2] = apply(baseFields[i+2], s.Values[i+2], low, 10000000)
	}
	for _, i := range [...]int{3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 16, 17} {
		low := int32(-100)
		if i >= 16 {
			low = 0
		}
		s.Modifiers[i] = apply(modifierFields[i], s.Modifiers[i], low, r.Max[i])
	}
}
