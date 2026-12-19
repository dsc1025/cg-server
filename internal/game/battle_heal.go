package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) effectiveRecovery(pos int) float64 {
	_, a := t.actorAt(pos)
	recovery := a.Values[6]
	if !a.modified {
		if a.Player != nil {
			recovery = a.Player.Status.Values[6]
		} else if a.Pet != nil {
			recovery = a.Pet.Status.Values[6]
		}
	}
	return float64(recovery) * (1 + float64(t.effectsEntry(pos).Fields[57])*.01)
}

func (t battleTargets) healFP(pos int, amount int32) {
	e, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	fp := min(v.MaxFP, v.FP+amount)
	switch {
	case a.Player != nil:
		a.Player.State.ForcePoint = fp
	case a.Pet != nil:
		a.Pet.Fields[10] = fp
		if e.Actor.Mount == a {
			e.Actor.splitRidingResource(1)
		}
	default:
		a.Enemy.FP = fp
	}
}

func (t battleTargets) healAmount(caster damageActor, target int, skill, fp bool, base, bonus int32) (int32, uint32, bool) {
	n, ok := t.draw(damageInt(float64(base)*.9), damageInt(float64(base)*1.1))
	if !ok {
		return 0, 0, false
	}
	if !fp {
		n = damageInt(t.effectiveRecovery(target) * .01 * float64(n))
	}
	if skill {
		field := 12
		if fp {
			field = 14
		}
		rate, valid := t.treatment(caster, t.data.Progression.Battle, field)
		if !valid {
			return 0, 0, false
		}
		n = speedInt(float32(n) * float32(rate) / 100)
	}
	_, d := t.actorAt(target)
	if d.TypeState == 2 {
		if skill {
			return 0, 0x10000000, true
		}
		return 0, 0, true
	}
	return max(0, n+bonus), 0, true
}

func (t battleTargets) healGroup(pos int, targets []int, skill, fp bool, base, bonus int32) (bool, bool) {
	caster, ok := t.damageView(pos, t.data.Enemies)
	if !ok || len(targets) > 20 {
		return false, false
	}
	_, a := t.actorAt(pos)
	processed := false
	for _, target := range targets {
		_, d := t.actorAt(target)
		if d == nil {
			continue
		}
		amount, flags, valid := t.healAmount(caster, target, skill, fp, base, bonus)
		if !valid {
			return false, false
		}
		if fp {
			t.healFP(target, amount)
		} else {
			t.healHP(target, amount)
			if t.Type == 1 && a.Player != nil {
				if skill && d.Player != nil && d.Player.State.Level < a.Player.State.Level {
					a.Player.State.HelpPoint++
				}
				if d.Pet != nil {
					a.Player.State.HealPetCount++
					if d.ActionFlags&0x20 == 0 {
						if !t.adjustLoyalty(d, 10) {
							return false, false
						}
						d.ActionFlags |= 0x20
					}
				}
			}
		}
		report := fmt.Sprintf("%X|d%X|", target, uint32(amount))
		if skill {
			report = fmt.Sprintf("%X|f%X|d%X|", target, flags, uint32(amount))
		}
		if !t.Output.Append(report) {
			return false, false
		}
		processed = true
	}
	return processed, t.Output.Append("FF|")
}

func (t battleTargets) recoveryItem(pos, slot int) bool {
	_, actor := t.actorAt(pos)
	if actor.State < 2 {
		return true
	}
	item := actor.Player.Items[slot]
	flat := "LF"
	resource := 0
	_, raw, found := strings.Cut(item.Text[3], "LP")
	if !found {
		_, raw, found = strings.Cut(item.Text[3], "FP")
		if !found {
			return true
		}
		resource, flat = 1, "FF"
	}
	var base, bonus int32
	fmt.Sscanf(raw, "%d", &base)
	if _, raw, found = strings.Cut(item.Text[3], flat); found {
		fmt.Sscanf(raw, "%d", &bonus)
	}
	targets, ok := t.selectTargets(pos, int(actor.Commands[0].Target), false)
	if !ok || t.notices.EquipmentChange == nil || !t.Output.Append(fmt.Sprintf("ITM|e0|r%X|%X|", pos, resource)) {
		return false
	}
	if len(targets) > 0 {
		t.checkTargetFame(actor, targets[0], true)
	}
	processed, ok := t.healGroup(pos, targets, false, resource == 1, base, bonus)
	if !ok || !processed {
		return ok
	}
	return actor.Player.Items[slot] == item && t.notices.EquipmentChange(actor.Number, -1, slot)
}
