package game

type magicDamage struct {
	amount   int32
	critical bool
}

func (t battleTargets) magicCritical(a damageActor, damage int32, m magicRules, missile bool) (magicDamage, bool) {
	result := magicDamage{amount: damage}
	if !m.critical {
		return result, true
	}
	high, unchanged := int32(9999), int32(100)
	if missile {
		high, unchanged = 99, 10000
	}
	rate := a.criticalRate()
	if m.criticalScale == 50 {
		rate >>= 1
	} else if m.criticalScale != unchanged {
		rate = rate * m.criticalScale / 100
	}
	draw, ok := t.draw(0, high)
	if !ok {
		return magicDamage{}, false
	}
	if rate > draw {
		result.critical = true
		result.amount = speedInt(float32(damage) * m.criticalDamage)
	}
	return result, true
}

func (t battleTargets) magicTreatment(a, d damageActor) (int32, int32, bool) {
	rows := t.data.Progression.Battle
	ar, ok := t.treatment(a, rows, 4)
	if !ok {
		return 0, 0, false
	}
	dr, ok := t.treatment(d, rows, 6)
	return ar, dr, ok
}

func (t battleTargets) magicAttackDamage(pos, target int, base int32, scale float32, rules BattleRules) (magicDamage, bool) {
	e, actor := t.actorAt(pos)
	_, victim := t.actorAt(target)
	a, ok := t.damageView(pos, t.data.Enemies)
	if !ok || actor == nil || victim == nil {
		return magicDamage{}, false
	}
	d, ok := t.damageView(target, t.data.Enemies)
	if !ok {
		return magicDamage{}, false
	}
	tech := actor.Commands[0].Tech
	grade, effect := int32(0), int32(-1)
	if skills := t.data.Skills; skills != nil {
		if index, found := skills.TechIndex[tech]; found {
			if index < 0 || index >= len(skills.Techs) {
				return magicDamage{}, false
			}
			f := &skills.Techs[index].Fields
			grade, effect = f[3], f[2]
		}
	}
	var bonus, riderBonus int32
	if actor.Player != nil {
		bonus = actor.Player.Status.Modifiers[16]
	}
	riding := e.Actor.Mount == actor && e.Actor.Player != nil
	if riding {
		riderBonus = e.Actor.Player.Status.Modifiers[16]
	}
	base = rules.Magic.amount(a.Kind, a.spirit, d.spirit, tech, grade, bonus, riding, riderBonus, base)
	tribe := strikeTribeRate(a, d, actor.Player, t.data)
	n, ok := t.magicElementDamage(actor, a, d, effect, base, tribe, rules)
	if !ok {
		return magicDamage{}, false
	}
	value := float32(n)
	if victim.Player != nil {
		level := tech % 10
		if a.Kind == 1 {
			level = grade - 1
		}
		rate, valid := t.data.RSS.Resistance(victim.Player.Status.Modifiers[17], level, func(lo, hi int) int {
			if lo == hi {
				return lo
			}
			return t.roll(lo, hi)
		})
		if !valid {
			return magicDamage{}, false
		}
		if rate > 0 {
			value -= float32(float64(float32(rate)) * .01 * float64(value))
		}
	}
	if d.action == 44 {
		n, ok = t.guardDamage(d, speedInt(value))
		if !ok {
			return magicDamage{}, false
		}
		value = float32(n)
	}
	if d.effects[67] > 0 {
		draw, valid := t.draw(30, 50)
		if !valid {
			return magicDamage{}, false
		}
		value *= float32(float64(draw) * .01)
	}
	value *= scale
	n = 1
	if value > 0 {
		n = speedInt(value)
	}
	result, ok := t.magicCritical(a, n, rules.Magic, false)
	if !ok {
		return magicDamage{}, false
	}
	ar, dr, ok := t.magicTreatment(a, d)
	if !ok {
		return magicDamage{}, false
	}
	result.amount = result.amount * ar * dr / 10000
	if target >= 0 && target < len(t.HitCounts) {
		t.HitCounts[target]++
	}
	if e.Actor.Number == actor.Number {
		result.amount = e.modifiedDamage(result.amount)
	}
	return result, true
}
