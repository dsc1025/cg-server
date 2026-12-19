package game

func (t battleTargets) counterRate(a *BattleActor, v BattleView) (int32, bool) {
	action := a.Commands[0].Action
	base, bonus := a.Counter, a.Modifiers[7]
	if !a.modified {
		if a.Player != nil {
			base = a.Player.Status.Modifiers[4]
		} else if a.Pet != nil {
			base = a.Pet.Status.Modifiers[4]
		}
	}
	if v.Kind != 1 {
		if action == 42 {
			return 80, true
		}
		if v.Kind == 3 {
			base += 4
		} else {
			base++
		}
		return max(1, base+bonus), true
	}
	rate := base + bonus + v.Luck
	if v.Weapon == 2 {
		rate += 3 * v.Luck
	} else if action == 42 {
		return 80, true
	}
	if action == 42 {
		return rate + 80, true
	}
	if t.coverPosition != -1 && action == 2502 {
		level := int32(-1)
		if skills := t.data.Skills; skills != nil {
			if i, found := skills.TechIndex[a.Commands[0].Tech]; found {
				if i < 0 || i >= len(skills.Techs) {
					return 0, false
				}
				level = skills.Techs[i].Fields[3]
			}
		}
		rate += min(16, level+9)
	}
	return rate, true
}

func (t battleTargets) counterTrigger(pos, target int) (bool, bool) {
	_, a := t.actorAt(pos)
	_, d := t.actorAt(target)
	if a == nil || d == nil {
		return false, true
	}
	v, _ := a.view(t.data.Enemies)
	dv, _ := d.view(t.data.Enemies)
	if v.HP < 1 || dv.HP < 1 || uint32(v.Weapon)-4 < 3 {
		return false, true
	}
	steal := d.Commands[0].Action == 64
	if uint32(dv.Weapon)-4 < 3 && (!steal || d.equipmentFlags()&1 == 0) {
		return false, true
	}
	action := a.Commands[0].Action
	switch action {
	case 0, 1, 2, 3, 6, 7, 9, 24, 81:
		return false, true
	}
	f := &t.effectsEntry(pos).Fields
	if action > 42 && action < 61 || a.ActionFlags&0x40 != 0 || f[66] > 0 || f[67] > 0 {
		return false, true
	}
	var rate, draw int32
	var ok bool
	if steal {
		rate, ok = t.strikeOption(d, "AR:", 50)
	} else {
		rate, ok = t.counterRate(a, v)
	}
	if !ok {
		return false, false
	}
	if t.selection != nil {
		draw = int32(selectionIndex(t.selection, 100))
	} else {
		draw, ok = t.draw(0, 99)
		if !ok {
			return false, false
		}
	}
	if !steal {
		draw++
	}
	return rate > draw && a.ActionFlags&0x80 == 0, true
}

func (e *BattleEntry) secondaryFactor() float32 {
	if e.Fields[44] > 0 {
		factor := (float32(e.Fields[45]) + 100) / 100
		if factor > 0 {
			return factor
		}
	}
	return 1
}

func (e *BattleEntry) modifiedDamage(n int32) int32 {
	if e.Fields[53] == 0 {
		return n
	}
	return damageInt(min(2147483646.0, float64(e.Fields[52]+100)*float64(n)/100))
}

func (s *strikeContext) counterStrike(pos, target int) (strikeResult, bool) {
	e, a := s.actorAt(pos)
	_, d := s.actorAt(target)
	if a == nil || d == nil {
		return strikeResult{}, false
	}
	action := a.Commands[0].Action
	if action != 41 && action != 42 {
		attack, critical, accuracy := a.Modifiers[0], a.Modifiers[4], a.Modifiers[5]
		percent := speedInt(float32(float64(s.factor) * 100))
		a.Modifiers[0], a.Modifiers[4], a.Modifiers[5] = 0, 0, 0
		d.Modifiers[1] = 0
		s.factor = 1
		a.Commands[0].Action = 4
		defer func() {
			a.Commands[0].Action = action
			a.Modifiers[0], a.Modifiers[4], a.Modifiers[5] = attack, critical, accuracy
			s.factor = float32(float64(percent) * 0.01)
		}()
	}
	s.secondary = e.secondaryFactor()
	previous := d.LastTarget
	out, ok := s.strike(pos, target, -1, -2, false)
	d.LastTarget = previous
	if !ok {
		return out, false
	}
	if pos < 20 && e.Actor.Number == a.Number {
		out.damage = e.modifiedDamage(out.damage)
	}
	if out.damage < 1 {
		out.damage = 0
	} else if action != 42 {
		out.damage = max(1, damageInt(float64(out.damage)*0.75))
	}
	return out, true
}
