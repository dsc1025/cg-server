package game

func (s *strikeContext) strikeStatus(actor *BattleActor, target int, flags *uint32) bool {
	e, d := s.actorAt(target)
	if d == nil || d.TypeState == 2 {
		return true
	}
	tech := inputTech(s.data.Skills, actor.Commands[0].Tech)
	o := supportOptions{t: s.battleTargets, actor: actor, tech: tech}
	var chance, duration int32
	if actor.Commands[0].Action == 4001 {
		if target >= 20 || e.Fields[50] > 0 {
			return true
		}
		var trigger, parameter int32
		if tech != nil && (!o.read("SR:", &chance) || !o.read("SR2:", &trigger) || !o.read("CH:", &duration) || !o.read("DD2:", &parameter)) {
			return false
		}
		draw, ok := s.draw(0, 9999)
		if ok && draw < chance {
			e.Fields[49], e.Fields[50], e.Fields[51], e.Fields[52], e.Fields[53] = int32(actor.Number), duration, trigger, parameter, 0
		}
		return ok
	}
	if tech == nil || e.afflicted() {
		return true
	}
	if !o.read("SR:", &chance) || !o.read("CH:", &duration) {
		return false
	}
	ailment, ok := s.magicOption(actor, "MD:", -1)
	if !ok {
		return false
	}
	if ailment == 255 {
		ailment, ok = s.draw(0, 5)
		if !ok {
			return false
		}
	}
	skill, ok := s.magicOption(actor, "SK:", -1)
	if !ok {
		return false
	}
	if skill < 0 {
		skill = tech.Fields[2]
	}
	if ailment < 0 {
		switch skill {
		case 75, 110, 1003:
			ailment = 0
		case 76, 77, 78, 79, 80:
			ailment = skill - 75
		default:
			return true
		}
	}
	if skill == 1003 {
		switch {
		case *flags&2 != 0:
			chance = 70
		case s.WeaponClass == 6:
			chance = chance * 3 / 4
		case s.WeaponClass == 5:
			chance = chance * 81 / 100
		}
	}
	applied, ok := s.inflict(target, int(ailment), chance, duration, s.rules.StatusResistanceMode, &o.parsed)
	if applied {
		*flags |= 0x80000
	}
	return ok
}
