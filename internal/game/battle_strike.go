package game

type strikeResult struct {
	target, cover                            int
	damage, outcome, dodgeRate, criticalRate int32
}

type strikeContext struct {
	battleTargets
	projectile        *battleProjectile
	rules             BattleRules
	factor, secondary float32
}

func (a damageActor) physics() uint32 {
	switch {
	case a.typeState == 2:
		return 0x10000000
	case a.effects[60] > 0:
		return 0x2000
	case a.effects[59] > 0:
		return 0x4000
	case a.effects[61] > 0:
		return 0x8000
	}
	return 0
}

func (a damageActor) strikeAgility(r BattleRules) float32 {
	v := float32(a.Agility)
	v = max(0, float32(float64(a.effects[56])*0.01*float64(v)+float64(v)))
	if threshold := float32(r.Threshold); v > threshold {
		v = (v-threshold)*r.ExcessRate + threshold
	}
	return max(1, v)
}

func (s strikeContext) dodge(a, d damageActor, def *BattleActor, out *strikeResult) (bool, bool) {
	if d.effects[66] > 0 || d.effects[67] > 0 || d.physics() != 0 {
		return false, true
	}
	if def.ActionFlags&0x80 != 0 {
		def.ActionFlags &^= 0x80
		return false, true
	}
	if def.ActionFlags&0x40 != 0 || d.action == 1 || d.action == 42 || d.action == 43 || d.action == 44 || d.action == 60 && def.equipmentFlags()&8 == 0 || a.action == 42 {
		return false, true
	}
	rates := [...]float32{1, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 52.5, 55, 57.5, 60, 62.5, 65, 67.5, 70}
	index := speedInt(d.strikeAgility(s.rules) / a.strikeAgility(s.rules) * 10)
	rate := float32(d.evasion) + (float32(d.modifiers[6]) + rates[min(28, max(10, index))-10]) - float32(a.modifiers[5]) - float32(a.accuracy)
	out.dodgeRate = speedInt(min(70, max(1, rate)) * 100)
	n, ok := s.draw(1, 10000)
	return n <= out.dodgeRate, ok
}

func (s strikeContext) baseStrike(a, d damageActor, actor *BattleActor, out *strikeResult) bool {
	out.criticalRate = a.criticalRate()
	n, ok := s.draw(1, 10000)
	if !ok {
		return false
	}
	critical := n < out.criticalRate
	tribe := strikeTribeRate(a, d, actor.Player, s.data)
	amount, ok := s.physicalBase(a, d, critical, tribe, s.rules, s.data.Progression.Battle)
	if !ok {
		return false
	}
	if critical {
		out.outcome = 1
		switch s.rules.CriticalMode {
		case 1:
			amount = damageInt(float64(amount) * float64(s.rules.CriticalRate))
		case 2, 3:
		default:
			level := float32(a.Level)
			if d.Level > 0 {
				level /= float32(d.Level)
			}
			amount += damageInt(float64(level) * float64(d.defense) * 0.5)
		}
	}
	out.damage = amount
	return true
}

func (s strikeContext) reduceStrike(a, d damageActor, covered bool, out *strikeResult) bool {
	amount := out.damage
	if a.action != 22 && a.action != 4003 && d.action == 1 && capable(&d.effects) {
		var ok bool
		amount, ok = s.guardDamage(d, amount)
		if !ok {
			return false
		}
	}
	ar, ok := s.treatment(a, s.data.Progression.Battle, 2)
	if !ok {
		return false
	}
	dr, ok := s.treatment(d, s.data.Progression.Battle, 6)
	if !ok {
		return false
	}
	amount = damageInt((float64(amount)*float64(ar)*float64(dr) + 5000) / 10000)
	if amount < 1 && d.physics() == 0 {
		n, ok := s.draw(0, 1)
		if !ok {
			return false
		}
		if n == 0 {
			switch {
			case covered:
				out.outcome = 0
			case d.action == 1:
				out.outcome = 4
			default:
				out.outcome = 2
			}
		}
	}
	out.damage = max(1, amount)
	return true
}

func (s *strikeContext) scaleStrike(a, d damageActor, actor *BattleActor, out *strikeResult) bool {
	damageRate := func(key string) (int32, bool) {
		if a.action == 9 || actor.Commands[0].Tech < 0 {
			if key == "DD:" {
				return -1, true
			}
			return 0, true
		}
		return s.strikeOption(actor, key, 0)
	}
	if a.action == 24 {
		e := s.effectsEntry(out.target)
		_, target := s.actorAt(out.target)
		if e != nil && e.Actor.Number == target.Number {
			count := int(e.Fields[42])
			if count < 0 || len(s.rules.RandomShot) == 0 {
				return false
			}
			s.factor = s.rules.RandomShot[min(count, len(s.rules.RandomShot)-1)]
			e.Fields[42]++
		}
	} else if a.action == 42 {
		rate, ok := damageRate("DD:")
		if !ok {
			return false
		}
		s.factor = float32(float64(float32(rate+100)) * 0.01)
	}
	out.damage = max(1, speedInt(float32(speedInt(float32(out.damage)*s.factor))*s.secondary))
	if a.action != 22 && a.action != 4003 && a.action != 76 {
		return true
	}
	key := "DD:"
	if a.action != 76 && d.action != 1 && d.action != 43 {
		out.outcome = 0
		valid := false
		if s.data.Skills != nil {
			_, valid = s.data.Skills.TechIndex[actor.Commands[0].Tech]
		}
		if a.action != 4003 || !valid {
			out.damage = 0
			return true
		}
		key = "DD2:"
	}
	rate, ok := damageRate(key)
	if !ok {
		return false
	}
	out.damage += damageInt(float64(rate) * 0.01 * float64(out.damage))
	return true
}

func (s *strikeContext) strike(attacker, target, mode, excluded int, collateral bool) (strikeResult, bool) {
	out := strikeResult{target: target, cover: excluded, dodgeRate: 100}
	a, ok := s.damageView(attacker, s.data.Enemies)
	if !ok {
		return out, false
	}
	d, ok := s.damageView(target, s.data.Enemies)
	if !ok {
		return out, false
	}
	_, actor := s.actorAt(attacker)
	_, def := s.actorAt(target)
	if collateral {
		out.cover = -1
		if !s.baseStrike(a, d, actor, &out) {
			return out, false
		}
		rate, ok := s.strikeOption(actor, "AR:", 1)
		out.damage = speedInt(float32(out.damage)*s.factor) * rate / 100
		return out, ok
	}
	def.LastTarget = -1
	if mode != 11 {
		miss, ok := s.dodge(a, d, def, &out)
		if !ok {
			return out, false
		}
		if miss {
			if a.action != 22 {
				out.outcome = 3
			}
			return out, true
		}
	}
	covered := false
	if a.action != 22 && !(a.action == 4003 && (d.action == 1 || d.action == 43)) && excluded != -2 {
		out.cover, ok = s.cover(attacker, target, excluded)
		if !ok {
			return out, false
		}
		if out.cover != -1 {
			covered = true
			def.LastTarget = int32(out.cover)
			out.target = out.cover
			d, ok = s.damageView(out.target, s.data.Enemies)
			if !ok {
				return out, false
			}
		}
	}
	if !s.baseStrike(a, d, actor, &out) || !s.reduceStrike(a, d, covered, &out) {
		return out, false
	}
	ok = s.scaleStrike(a, d, actor, &out)
	return out, ok
}
