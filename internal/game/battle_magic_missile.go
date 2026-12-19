package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) missilePower(actor *BattleActor, a damageActor, m magicRules) (int32, bool) {
	power, spirit, rate := int32(90), int32(120), int32(7)
	if skills := t.data.Skills; skills != nil {
		if index, found := skills.TechIndex[actor.Commands[0].Tech]; found {
			if index < 0 || index >= len(skills.Techs) {
				return 0, false
			}
			tech := &skills.Techs[index]
			level := max(0, min((tech.Fields[3]-1)%30, m.maxLevel))
			power += 70 * level
			spirit += 20 * level
			for i, key := range [...]string{"AR:", "MND:", "MR:"} {
				field := [...]*int32{&power, &spirit, &rate}[i]
				if _, raw, present := strings.Cut(tech.Text[2], key); present {
					fmt.Sscanf(raw, "%d", field)
				}
				n, ok := t.skillOption(actor, t.data, tech, key, *field)
				if !ok {
					return 0, false
				}
				*field = n
			}
		}
	}
	if a.spirit < spirit {
		power -= (spirit - a.spirit) * rate / 4
	} else {
		power += (a.spirit - spirit) * rate / 8
	}
	return missileStat(power, a.effects[55], a.modifiers[3]), true
}

func missileStat(value, percent, bonus int32) int32 {
	if percent != 0 {
		change := float32(float32(percent) / 100 * float32(value))
		value = speedInt(change + float32(value))
	}
	return max(1, value+bonus)
}

func (t battleTargets) missileDamage(pos, target, count int, rules BattleRules) (magicDamage, bool) {
	if count < 1 || count > 20 {
		return magicDamage{}, false
	}
	_, actor := t.actorAt(pos)
	a, ok := t.damageView(pos, t.data.Enemies)
	if !ok {
		return magicDamage{}, false
	}
	d, ok := t.damageView(target, t.data.Enemies)
	if !ok {
		return magicDamage{}, false
	}
	if target >= 0 && target < len(t.HitCounts) {
		t.HitCounts[target]++
	}
	power, ok := t.missilePower(actor, a, rules.Magic)
	if !ok {
		return magicDamage{}, false
	}
	defense := missileStat(d.defense, d.effects[54], d.modifiers[1])
	tribe := strikeTribeRate(a, d, actor.Player, t.data)
	rows := t.data.Progression.Battle
	ae, ok := t.damageElements(a, rows)
	if !ok {
		return magicDamage{}, false
	}
	de, ok := t.damageElements(d, rows)
	if !ok {
		return magicDamage{}, false
	}
	element := elementRate(ae, de, rules.Magic.elementRate, rules.Magic.elementLimit)
	value := (float64(element) + 100 + float64(tribe)) * float64(power) * float64(power) / 100 / float64(power/3+defense)
	if d.effects[67] > 0 {
		n, valid := t.draw(30, 50)
		if !valid {
			return magicDamage{}, false
		}
		value = float64(n) * value / 100
	}
	damage := damageInt(value)
	if d.Kind == 2 && (a.Kind == 1 && a.tribe != 9 || a.Kind == 3 && d.tribe != 9) {
		damage = speedInt(float32(damage) * .01 * 120)
	} else if a.Kind == 2 && a.tribe != 9 {
		damage = speedInt(float32(damage) * .01 * 80)
	}
	de, ok = t.damageElements(d, rows)
	if !ok {
		return magicDamage{}, false
	}
	damage = fieldDamage(de, t.MagicFlags, t.FieldRate, damage)
	if d.action == 1 || d.action == 44 {
		damage, ok = t.guardDamage(d, damage)
		if !ok {
			return magicDamage{}, false
		}
	}
	damage = damageInt(float64(100-10*count) * float64(damage) / 100)
	ar, dr, ok := t.magicTreatment(a, d)
	if !ok {
		return magicDamage{}, false
	}
	damage = damageInt(float64(damage) * float64(ar) * float64(dr) / 10000)
	result, ok := t.magicCritical(a, damage, rules.Magic, true)
	result.amount = max(1, result.amount)
	return result, ok
}
