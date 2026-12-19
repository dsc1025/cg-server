package game

import (
	"fmt"
	"strings"
)

type battleProjectile struct {
	id, bonus, ailment, chance, scratch int32
	parse                               bool
	name                                string
}

func (p *battleProjectile) prepare(s *strikeContext, target int, damage *int32) (int32, int32, bool) {
	_, d := s.actorAt(target)
	e := s.effectsEntry(target)
	if d == nil || e == nil {
		return 0, 0, false
	}
	status, applied, factor := int32(0), int32(1), 1
	if p.parse {
		status = p.ailment + 1
	}
	existing := int32(0)
	for i, n := range e.Fields[65:71] {
		if n > 0 {
			existing = int32(i) + 1
			break
		}
	}
	switch {
	case existing == 3 && p.parse && p.ailment == 2:
		e.Fields[67], d.PendingStatus = 0, 0
		status, applied, factor = 0, 0, 2
	case existing != 0 && existing != 2:
		status = existing
	case existing == 2 && !p.parse:
		applied = 0
	case existing == 2 && p.ailment == 1:
		status = 2
	default:
		d.PendingStatus = 0
		applied = 0
		if p.parse {
			hit, ok := s.inflict(target, int(p.ailment), p.chance, *damage, s.rules.StatusResistanceMode, &p.scratch)
			if !ok {
				return 0, 0, false
			}
			if hit {
				applied = 1
				d.PendingStatus, d.PendingRate = status, 0
			}
		}
	}
	*damage = damageInt(float64(*damage+p.bonus) * float64(factor))
	return status, applied, true
}

func (t battleTargets) throwBomb(pos, slot int, rules BattleRules) bool {
	e, a := t.actorAt(pos)
	l := a.Player
	item := l.Items[slot]
	if a.State < 2 || item.Fields[3] != 51 || uint32(item.Fields[11]-1) > 10 {
		return true
	}
	learned := false
	for _, skill := range l.Skills {
		for _, id := range skill.Techs {
			if id == -1 {
				break
			}
			if id == 200200 {
				learned = true
				break
			}
		}
		if learned {
			break
		}
	}
	if !learned {
		return true
	}
	cmd := &a.Commands[0]
	target := int(cmd.Target)
	cmd.Action, cmd.Tech, cmd.Target = 38, item.Fields[11]+200199, int32(slot)
	targets, ok := t.selectTargets(pos, target, true)
	if !ok {
		return false
	}
	paid, ok := t.chargeSkill(pos)
	if !ok || !paid {
		return ok
	}
	cost, ok := t.skillCost(a)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|w%X|a%X|", uint32(cmd.Tech), uint32(cost), uint32(t.Animation), pos)) {
		return false
	}
	attack, critical := a.Modifiers[0], l.Status.Modifiers[3]
	a.Modifiers[0], l.Status.Modifiers[3] = 0, 0
	defer func() { a.Modifiers[0], l.Status.Modifiers[3] = attack, critical }()
	text := item.Text[3]
	name := l.State.Name
	p := battleProjectile{id: item.Fields[0], bonus: item.Fields[18], name: name[:min(32, len(name))], parse: len(text) != 1}
	if _, raw, found := strings.Cut(text, "ST:"); found {
		fmt.Sscanf(raw, "%d", &p.ailment)
	}
	if _, raw, found := strings.Cut(text, "SR:"); found {
		fmt.Sscanf(raw, "%d", &p.chance)
	}
	s := strikeContext{battleTargets: t, projectile: &p, rules: rules, factor: 1, secondary: e.secondaryFactor()}
	for _, n := range targets {
		if _, d := t.actorAt(n); d != nil {
			d.ActionFlags |= 0x80
		}
		attempt := 0
		for ; attempt < 200 && n >= 0; attempt++ {
			_, d := t.actorAt(n)
			if n != pos && t.available(n) && d.State != 5 && t.available(pos) {
				if _, valid := s.attackOnce(pos, n, 6, false); !valid {
					return false
				}
				break
			}
			if !t.available(pos) || l.State.HP < 1 {
				break
			}
			n, ok = t.retarget(pos, target)
			if !ok {
				return false
			}
		}
		if attempt >= 199 || !t.available(pos) || l.State.HP < 1 {
			break
		}
	}
	return t.Output.Append("FF|") && l.Items[slot] == item && t.notices.EquipmentChange != nil && t.notices.EquipmentChange(a.Number, -1, slot)
}
