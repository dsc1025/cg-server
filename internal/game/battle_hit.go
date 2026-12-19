package game

import (
	"fmt"
	"strings"
)

type battleBarrier struct{ tech, duration int32 }

func (t battleTargets) barrier(attacker, target int) (bool, bool) {
	entry, a := t.actorAt(attacker)
	if a == nil || t.AtPosition(target) == nil {
		return false, false
	}
	v, _ := a.view(t.data.Enemies)
	if v.Kind == 2 {
		return false, true
	}
	side := target / 10
	if target >= 50 {
		side = target - 50
	}
	wall := &t.barriers[side]
	if wall.tech == 0 {
		return false, true
	}
	if wall.duration < 1 {
		wall.tech = 0
		return false, true
	}
	skills := t.data.Skills
	if skills == nil {
		return false, false
	}
	i, ok := skills.TechIndex[wall.tech]
	if !ok {
		return false, true
	}
	if i < 0 || i >= len(skills.Techs) {
		return false, false
	}
	_, raw, found := strings.Cut(skills.Techs[i].Text[2], "AR:")
	if !found {
		return false, true
	}
	var mode int32
	if _, err := fmt.Sscanf(raw, "%d", &mode); err != nil {
		return false, false
	}
	switch mode {
	case 0:
		i, ok = skills.TechIndex[a.Commands[0].Tech]
		if !ok {
			return false, true
		}
		if i < 0 || i >= len(skills.Techs) {
			return false, false
		}
		skill := skills.Techs[i].Fields[2]
		return skill == 4 || skill >= 23 && skill <= 30 || skill == 95 || skill == 1011, true
	case 1:
		return v.Kind != 1 || a.TypeState == 0, true
	case 2:
		return v.Kind != 3 || entry.Actor.Mount != a, true
	case 3:
		return v.Kind != 70, true
	}
	return false, true
}

func (t battleTargets) guardRate(a *BattleActor) (int32, bool) {
	cmd := a.Commands[0]
	if cmd.Action == 9 || cmd.Tech < 0 {
		return -1, true
	}
	skills := t.data.Skills
	if skills == nil {
		return 0, true
	}
	i, found := skills.TechIndex[cmd.Tech]
	if !found {
		return 0, true
	}
	if i < 0 || i >= len(skills.Techs) {
		return 0, false
	}
	tech := &skills.Techs[i]
	var rate, value int32
	for _, key := range [...]string{"RS:", "RE:"} {
		_, raw, found := strings.Cut(tech.Text[2], key)
		if !found {
			continue
		}
		fmt.Sscanf(raw, "%d", &value)
		var ok bool
		value, ok = t.skillOption(a, t.data, tech, key, value)
		if !ok {
			return 0, false
		}
		if key == "RE:" {
			return t.draw(rate, value)
		}
		rate = value
	}
	return rate, true
}

type physicalHit struct {
	amount, flags    int32
	victim, severity int
}

func recordBattleDamage(entry *BattleEntry, actor *BattleActor, hp int32) {
	switch {
	case actor.Player != nil:
		actor.Player.State.HP = hp
		actor.Player.State.DamageCount++
	case actor.Pet != nil:
		actor.Pet.Fields[9] = hp
		if entry.Actor.Mount == actor {
			entry.Actor.splitRidingResource(0)
		}
		actor.Pet.Fields[35]++
	default:
		actor.Enemy.HP = hp
		actor.damageCount++
	}
}

func (t battleTargets) finishHit(hit *physicalHit, proposed int32) {
	t.finishDamage(hit, proposed, false)
}
func (t battleTargets) finishDamage(hit *physicalHit, proposed int32, drain bool) {
	entry, actor := t.actorAt(hit.victim)
	v, _ := actor.view(t.data.Enemies)
	hp := max(0, proposed)
	if !drain && v.Kind == 70 && proposed <= 0 {
		hit.amount--
		hp = 1
	}
	recordBattleDamage(entry, actor, min(hp, v.MaxHP))
	threshold := float64(v.MaxHP)*1.2 + 20
	if float64(hit.amount) >= threshold || !drain && actor.ActionFlags&0x40 != 0 {
		actor.overkill = 0
		hit.severity = 2
	} else if proposed < 0 {
		actor.overkill -= proposed
		if float64(actor.overkill) >= threshold {
			actor.overkill = 0
			hit.severity = 1
		}
	}
}

func (e *BattleEntry) consumeProtection() {
	e.Fields[7] = 0
	clear(e.Fields[59:65])
}

func reducedHit(amount, rate int32) int32 {
	return damageInt(float64(rate)*-0.01*float64(amount) + float64(amount))
}

func (t battleTargets) physicalHit(attacker, target int, damage, flags int32, mode int) (physicalHit, bool) {
	hit := physicalHit{amount: damage, flags: flags, victim: target}
	_, a := t.actorAt(attacker)
	_, d := t.actorAt(target)
	if a == nil || d == nil {
		return hit, false
	}
	if damage < 0 {
		return hit, true
	}
	if mode == 0 && flags != -1 {
		blocked, ok := t.barrier(attacker, target)
		if !ok {
			return hit, false
		}
		if blocked {
			hit.flags = 0x20000000
			return hit, true
		}
	}
	av, _ := a.view(t.data.Enemies)
	dv, _ := t.damageView(target, t.data.Enemies)
	entry := t.effectsEntry(target)
	effect := dv.physics()
	cmd := a.Commands[0]
	breaker := cmd.Action == 22 || cmd.Action == 4003
	if flags == -1 {
		if effect != 0x10000000 {
			effect = 0
		}
	} else {
		if damage == 0 && effect != 0 && !breaker {
			damage = 1
		}
		if effect == 0x2000 && flags != -3 {
			if av.Ranged(cmd.Action, cmd.Tech) {
				if cmd.Action != 64 || a.equipmentFlags()&1 == 0 {
					flags = -2
				}
			} else if mode != 1 && (cmd.Action == 18 || cmd.Action == 28 || cmd.Action == 33 || cmd.Action == 4000) {
				flags = -2
			}
		}
	}
	guard := dv.action == 43 && !breaker && capable(&entry.Fields) && mode != 2
	var reduction int32
	if guard && flags != -2 {
		var ok bool
		reduction, ok = t.guardRate(d)
		if !ok {
			return hit, false
		}
	}
	respect := !breaker || dv.action == 43 || dv.action == 1
	proposed := dv.HP
	switch {
	case respect && effect == 0x10000000:
		damage, flags = 0, 0x10000000
	case respect && (effect == 0x4000 || effect == 0x2000):
		parameter := entry.Fields[7]
		entry.consumeProtection()
		if flags != -3 && (effect == 0x4000 || flags != -2) {
			if effect == 0x2000 && dv.Kind != 70 {
				parameter = 0
			}
			value := float32(reducedHit(damage, reduction))
			scaled := float32(value * float32(float64(parameter)*0.01))
			damage = speedInt(scaled + value)
			if effect == 0x4000 {
				proposed += damage
			} else {
				hit.victim = attacker
				proposed = av.HP - damage
			}
		}
		flags = int32(effect)
	case respect && effect == 0x8000:
		if entry.Fields[7] < 2 {
			entry.consumeProtection()
		} else {
			entry.Fields[7]--
		}
		flags = 0x8000
	case respect && flags == -2:
		entry.consumeProtection()
	default:
		flags = 0
		damage = reducedHit(damage, reduction)
		if guard {
			flags = 0x400
			damage = max(1, damage)
		}
		proposed -= damage
	}
	hit.amount, hit.flags = damage, flags
	t.finishHit(&hit, proposed)
	return hit, true
}
