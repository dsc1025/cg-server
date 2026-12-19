package game

func (t battleTargets) spellElements(actor *BattleActor, a damageActor, effect int32) ([4]float32, bool) {
	var source [4]float32
	if effect == 31 {
		offset := 0
		if a.reverse > 0 {
			offset = 2
		}
		for i := range source {
			source[i] = float32(a.elements[(offset+i)&3])
		}
	} else {
		if effect >= 19 && effect <= 30 {
			source[(effect-19)&3] = 100
		}
		for i, key := range [...]string{"M1:", "M2:", "M3:", "M4:"} {
			n, ok := t.magicOption(actor, key, -1)
			if !ok {
				return source, false
			}
			if n >= 0 {
				source[i] = float32(n)
			}
		}
	}
	if a.typeState != 0 {
		n, ok := t.treatment(a, t.data.Progression.Battle, 18)
		i := a.treatedElement
		if !ok || i < 0 || i >= 4 {
			return source, false
		}
		if n <= 0 {
			n = 100
		}
		source[i] = float32(n) * source[i] / 100
		prev := (i + 3) & 3
		source[prev] = 100 * source[prev] / float32(n)
	}
	return source, true
}

// The skill component rounds after the cross-products. The character component
// truncates and uses a single-precision multiplier before taking differences.
func magicElementRate(a, d [4]float32, rate, limit int32, spell bool) int32 {
	at, dt := limitElements(&a, limit), limitElements(&d, limit)
	var scaled [4]float64
	for i, v := range d {
		if spell {
			scaled[i] = float64(v) * .01 * float64(rate)
		} else {
			scaled[i] = float64(v * float32(float64(float32(rate))*.01))
		}
	}
	var value float64
	for i, v := range a {
		value += float64(v) * .01 * float64(float32(scaled[(i+1)&3]-scaled[(i+3)&3]))
	}
	value += float64(at) * .01 * float64(rate)
	value -= float64(dt) * .01 * float64(rate)
	if spell {
		value += .5
	}
	return damageInt(value)
}

func (t battleTargets) magicElementDamage(actor *BattleActor, a, d damageActor, effect, base, tribe int32, rules BattleRules) (int32, bool) {
	source, ok := t.spellElements(actor, a, effect)
	if !ok {
		return 0, false
	}
	rows := t.data.Progression.Battle
	target, ok := t.damageElements(d, rows)
	if !ok {
		return 0, false
	}
	ae, ok := t.damageElements(a, rows)
	if !ok {
		return 0, false
	}
	de, ok := t.damageElements(d, rows)
	if !ok {
		return 0, false
	}
	relation := magicElementRate(ae, de, rules.ElementRate, rules.ElementLimit, false)
	element := magicElementRate(source, target, rules.Magic.elementRate, rules.Magic.elementLimit, true)
	draw, ok := t.draw(95, 105)
	if !ok {
		return 0, false
	}
	product := (relation + 100) * base
	damage := float32(float64(product) * .01 * (float64(float32(element+tribe+100)) * .01) * float64(float32(draw)/100))
	if a.Kind == 1 && d.Kind == 2 {
		damage = float32(float64(damage) * 1.2)
	}
	de, ok = t.damageElements(d, rows)
	if !ok {
		return 0, false
	}
	return fieldDamage(de, t.MagicFlags, t.FieldRate, speedInt(damage)), true
}
