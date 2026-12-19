package game

import "github.com/dsc1025/cg-server/internal/resource"

type damageActor struct {
	BattleView
	action, tribe, effectiveTribe, job, defaultPet       int32
	attack, defense, spirit, critical, accuracy, evasion int32
	typeState, treatment, treatedElement, reverse        int32
	elements                                             [4]int32
	modifiers                                            [8]int32
	effects                                              [76]int32
}

func (b *BattleRuntime) damageView(position int, defs *resource.Enemies) (damageActor, bool) {
	e, a := b.actorAt(position)
	if a == nil {
		return damageActor{}, false
	}
	v, _ := a.view(defs)
	if e.Actor.Mount != nil {
		e = b.targets(nil).effectsEntry(position)
	}
	values := a.Values
	out := damageActor{BattleView: v, action: a.Commands[0].Action, tribe: a.Tribe, effectiveTribe: a.EffectiveTribe, job: a.Job, defaultPet: a.DefaultPet,
		typeState: a.TypeState, treatment: a.Treatment, treatedElement: a.TreatedElement, elements: a.Elements,
		critical: a.Critical, accuracy: a.Accuracy, evasion: a.Evasion, modifiers: a.Modifiers, effects: e.Fields, reverse: e.Fields[72]}
	if l := a.Player; l != nil {
		out.tribe, out.effectiveTribe, out.job, out.defaultPet = l.State.Tribe, l.Status.Tribe, l.State.MainJob, l.State.DefaultPet
		out.elements = l.Status.Elements
		out.critical, out.accuracy, out.evasion = l.Status.Modifiers[3], l.Status.Modifiers[5], l.Status.Modifiers[6]
		if !a.modified {
			values = l.Status.Values
		}
	} else if p := a.Pet; p != nil {
		out.tribe, out.effectiveTribe, out.job, out.defaultPet = p.Fields[17], p.Fields[17], p.Fields[50], p.Fields[64]
		out.elements = p.Status.Elements
		out.critical, out.accuracy, out.evasion = p.Status.Modifiers[3], p.Status.Modifiers[5], p.Status.Modifiers[6]
		if !a.modified {
			values = p.Status.Values
		}
	}
	out.attack, out.defense, out.spirit = values[2], values[3], values[5]
	return out, true
}

func (a damageActor) criticalRate() int32 {
	base, bonus := a.critical, a.modifiers[4]
	switch a.Kind {
	case 1:
		base += a.Luck
		if a.Weapon == 1 {
			base += 3 * a.Luck
		}
		switch a.Weapon {
		case 6:
			bonus /= 2
		case 5:
			bonus = bonus * 2 / 3
		}
	case 3:
		base += 4
	default:
		base++
	}
	return (base + bonus) * 100
}

func (r BattleRules) capped(n int32) int32 {
	if n <= r.Threshold {
		return n
	}
	return speedInt(float32(float32(n-r.Threshold)*r.ExcessRate) + float32(r.Threshold))
}

func (b *BattleRuntime) physicalBase(a, d damageActor, critical bool, tribe int32, r BattleRules, rows [][20]int32) (int32, bool) {
	attack, defense := a.attack, d.defense
	if d.effects[54] != 0 {
		defense = damageInt(float64(d.effects[54])*0.01*float64(defense) + float64(defense))
	}
	if a.effects[55] != 0 {
		attack = damageInt(float64(a.effects[55])*0.01*float64(attack) + float64(attack))
	}
	attack = r.capped(attack + a.modifiers[0])
	defense += d.modifiers[1]
	if critical && r.CriticalMode == 3 {
		defense = damageInt(float64(defense) * float64(r.CriticalRate))
	}
	defense = r.capped(defense)
	if attack < 0 {
		return b.draw(0, 1)
	}
	ae, ok := b.damageElements(a, rows)
	if !ok {
		return 0, false
	}
	de, ok := b.damageElements(d, rows)
	if !ok {
		return 0, false
	}
	element := elementRate(ae, de, r.ElementRate, r.ElementLimit)
	n, ok := b.draw(90, 110)
	if !ok {
		return 0, false
	}
	value := float32(1)
	if attack != 0 {
		x := float32(attack)
		factor := float32(element) + 100 + float32(tribe)
		if defense < 0 {
			value = float32(-defense) + x*x/(x/3)
		} else {
			value = x * x / (float32(defense) + x/3)
		}
		value = value * factor * 0.01 * (float32(n) / 100)
	}
	if d.effects[67] > 0 {
		n, ok = b.draw(30, 50)
		if !ok {
			return 0, false
		}
		value *= float32(float64(n) * 0.01)
	}
	amount := speedInt(value)
	value = float32(amount)
	switch a.Kind {
	case 1:
		if d.Kind == 2 && a.tribe != 9 {
			amount = speedInt(value * 0.01 * 120)
			value = float32(amount)
		}
		if r.RescuePercent >= 0 && (a.job == 140 || a.Weapon != -1) && a.action != 18 && a.action != 4000 {
			amount = damageInt(float64(r.RescuePercent)*float64(amount)*0.01 + float64(amount))
			value = float32(damageInt(float64(amount) * 100 * 0.01))
		}
	case 3:
		if d.Kind == 2 && d.tribe != 9 {
			value = value * 0.01 * 120
		}
	case 2:
		if a.tribe != 9 {
			value = value * 0.01 * 80
		}
	}
	amount = speedInt(float32(speedInt(value)))
	de, ok = b.damageElements(d, rows)
	if !ok {
		return 0, false
	}
	return speedInt(float32(fieldDamage(de, b.MagicFlags, b.FieldRate, amount))), true
}

func (b *BattleRuntime) guardDamage(d damageActor, damage int32) (int32, bool) {
	n, ok := b.draw(1, 100)
	if !ok {
		return 0, false
	}
	if d.Kind == 1 && d.defaultPet == -1 {
		switch {
		case n < 6:
			return 1, true
		case n < 21:
			return damage / 5, true
		case n < 41:
			return damageInt(float64(damage) * 0.3), true
		case n < 71:
			return damageInt(float64(damage) * 0.4), true
		}
	} else {
		switch {
		case n < 26:
			return 1, true
		case n < 51:
			return damage / 10, true
		case n < 71:
			return damage / 5, true
		case n < 86:
			return damageInt(float64(damage) * 0.3), true
		case n < 96:
			return damageInt(float64(damage) * 0.4), true
		}
	}
	return damage / 2, true
}
