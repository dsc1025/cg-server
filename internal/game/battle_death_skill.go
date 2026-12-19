package game

import "fmt"

func (t battleTargets) accountSkillDeath(pos int, a, d *BattleActor) bool {
	if t.AccountingMode == 1 {
		return t.specialDeaths([]int{pos})
	}
	d.countDeath()
	if d.Enemy.Kind == 2 && a.Enemy.Kind != 2 && a != d {
		t.grantKillCredit(a, *d.experienceValue(), false)
		return t.collectLoot(d.Spawn, false)
	}
	return true
}

func (t battleTargets) resolveDeathSkill(pos, target int, action int32, flags *uint32) bool {
	_, a := t.actorAt(pos)
	e, d := t.actorAt(target)
	if a == nil || d == nil {
		return false
	}
	if _, dead := d.view(t.data.Enemies); dead&1 != 0 {
		return true
	}
	severe := action == 34
	severity := 0
	if severe {
		// Instant death sets the removal state without writing HP.
		severity = 1
		d.ActionFlags |= 1
		d.State = 6
	} else {
		t.zeroBattleHP(e, d)
	}
	if !t.accountSkillDeath(pos, a, d) {
		return false
	}
	if action == 26 {
		t.killFame(a, d, false)
	}
	if !t.physicalDeath(e, d, severity) {
		return false
	}
	if action != 26 {
		applied, ok := t.applyInjury(target, pos, !severe, 0)
		if !ok {
			return false
		}
		if applied {
			*flags |= 0x200000
		}
	}
	return t.creditDefeat(a, d, false, severe) && t.deathPenalty(e, d, a, severe)
}

func (t battleTargets) deathSkill(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := &a.Commands[0]
	target := int(cmd.Target)
	_, d := t.actorAt(target)
	if cmd.Action == 26 {
		if d == nil || target == pos {
			return true
		}
		flags := uint32(0x80020)
		return t.Output.Append(fmt.Sprintf("SKL|s%X|f0|i49|l1E|pFFFFFFFF|%X|a%X|", uint32(cmd.Tech), uint32(t.Animation), pos)) && t.resolveDeathSkill(pos, target, 26, &flags) && t.Output.Append(fmt.Sprintf("d%X|f80020|A|FF|", target))
	}
	if cmd.Action == 34 && d == nil {
		next, ok := t.retarget(pos, target)
		if !ok {
			return false
		}
		cmd.Target = int32(next)
		target = next
		_, d = t.actorAt(target)
		if d == nil {
			return true
		}
	}
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return ok
	}
	if cmd.Action == 73 {
		return t.forcedDeath(pos, target, a, v)
	}
	rate := t.instantRate
	if tech := inputTech(t.data.Skills, cmd.Tech); tech != nil {
		opts := supportOptions{t: t, actor: a, tech: tech, parsed: rate}
		if !opts.read("SR:", &rate) {
			return false
		}
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	view, ok := t.damageView(target, t.data.Enemies)
	if !ok {
		return false
	}
	defense := view.physics()
	t.instantRate = t.levelRate(rate, v.Level, d)
	if defense == 0x2000 {
		t.instantRate = 100
	}
	draw, ok := t.draw(0, 100)
	if !ok {
		return false
	}
	flags := uint32(8)
	caster, victim := pos, target
	if draw < t.instantRate {
		switch defense {
		case 0x4000:
			flags = 0x84000
			t.effectsEntry(target).consumeProtection()
		case 0x8000:
			flags = 0x88000
			entry := t.AtPosition(target)
			if entry.Fields[7] > 1 {
				entry.Fields[7]--
			} else {
				t.effectsEntry(target).consumeProtection()
			}
		default:
			flags = 0x80020
			if defense == 0x2000 {
				caster, victim = target, pos
				flags |= 0x2000
			}
			if !t.resolveDeathSkill(caster, victim, 34, &flags) {
				return false
			}
		}
	}
	if !t.Output.Append(fmt.Sprintf("d%X|f%X|FF|", target, flags)) {
		return false
	}
	_, ok = t.paySkill(caster)
	return ok
}

func (t battleTargets) forcedDeath(pos, target int, a *BattleActor, v BattleView) bool {
	targets, ok := t.selectTargets(pos, target, false)
	if !ok || len(targets) == 0 {
		return ok
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		return t.blockedSpell(v.Name)
	}
	rate, ok := t.strikeOption(a, "SR:", 1)
	if !ok {
		return false
	}
	for _, p := range targets {
		_, d := t.actorAt(p)
		if d == nil {
			continue
		}
		draw, ok := t.draw(0, 99)
		if !ok {
			return false
		}
		if notify := t.notices.ForcedDeath; notify != nil {
			view, _ := d.view(t.data.Enemies)
			notify(view.Name[:min(len(view.Name), 32)], rate, draw < rate)
		}
		var flags uint32
		if draw < rate {
			flags = 0x80020
			if !t.resolveDeathSkill(pos, p, 73, &flags) {
				return false
			}
		}
		if !t.Output.Append(fmt.Sprintf("%X|f%X|", p, flags)) {
			return false
		}
	}
	_, ok = t.paySkill(pos)
	return ok && t.Output.Append("FF|")
}
