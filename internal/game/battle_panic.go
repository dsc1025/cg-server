package game

func panicChance(chance, stat, skill int32, mode uint32) int32 {
	if mode&1 == 0 {
		chance -= damageInt(float64(stat) * 0.01 * float64(chance))
	}
	if mode&2 == 0 {
		if mode&4 == 0 {
			chance -= skill * 100
		} else if skill >= 100 || chance <= 0 {
			return 0
		} else if skill != 0 {
			chance = max(1, (100-skill)*chance/100)
		}
	}
	return max(0, chance)
}

func (s *strikeContext) panicHit(a *BattleActor, target int) (int32, bool) {
	v, _ := a.view(s.data.Enemies)
	cost, ok := s.skillCost(a)
	if !ok || cost > v.FP {
		return 0, ok
	}
	o := supportOptions{t: s.battleTargets, actor: a, tech: inputTech(s.data.Skills, a.Commands[0].Tech)}
	chance, duration := int32(0), int32(3)
	if o.tech != nil && !o.read("SR:", &chance) {
		return 0, false
	}
	e, d := s.actorAt(target)
	if d == nil || d.TypeState == 2 || e.afflicted() {
		return 0, true
	}
	if o.tech != nil && !o.read("CH:", &duration) {
		return 0, false
	}
	choice, ok := s.draw(0, 4)
	if !ok || choice == 0 {
		return 0, ok
	}
	ailment := [...]int{-1, 1, 3, 4, 5}[choice]
	var ids []int32
	var mask uint32
	if ailment == 5 {
		ids = s.sealSlots(d)
		mask, ok = s.selectSeal(d, ids)
		if !ok || mask == 0 {
			return 0, ok
		}
	}
	mode := s.rules.StatusResistanceMode
	var skill, percent int32
	if mode&2 == 0 {
		skill, percent, ok = s.skillResistance(d, ailment, &o.parsed)
		if !ok {
			return 0, false
		}
	}
	threshold := panicChance(chance*100, d.resistance(ailment), skill, mode)
	draw, ok := s.draw(0, 9999)
	if !ok || draw >= threshold {
		return 0, ok
	}
	id := 701 + 2*int32(ailment)
	s.statusNotice(target, id, duration)
	if percent != 0 {
		if percent < -99 || duration < 1 {
			duration = 0
		} else {
			duration = max(1, (percent+100)*duration/100)
		}
	}
	if ailment == 5 {
		e.Fields[6], e.Fields[70] = int32(mask), int32(mask)
		if !s.cancelSealed(target, d, ids, mask, false) {
			return 0, false
		}
	} else {
		e.Fields[65+ailment] = duration
	}
	if skill != 0 {
		s.statusNotice(target, id+1, duration)
	}
	return int32(ailment + 1), true
}
