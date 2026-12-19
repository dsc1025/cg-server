package game

import "fmt"

func statusCode(effect, override, grade int32) uint32 {
	if override >= 0 {
		effect = override + 32
	}
	if grade >= 16 && grade <= 30 {
		grade = 15
	}
	return uint32(effect)*100 + uint32(max(grade, 1)-1)
}

func (t battleTargets) statusNotice(pos int, id, duration int32) {
	if t.notices.StatusMessage == nil {
		return
	}
	_, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	slot := t.rosterSlot(pos)
	if pos >= 50 {
		slot = pos
	}
	t.notices.StatusMessage(id, v.Name[:min(32, len(v.Name))], slot, duration)
}

func (t battleTargets) inflict(target, ailment int, chance, duration int32, mode uint32, scratch *int32) (bool, bool) {
	_, a := t.actorAt(target)
	if a == nil || ailment < 0 || ailment >= 6 {
		return false, false
	}
	var skill, percent int32
	if mode&2 == 0 {
		var ok bool
		skill, percent, ok = t.skillResistance(a, ailment, scratch)
		if !ok {
			return false, false
		}
	}
	threshold, turns := statusResistance(chance, duration, a.resistance(ailment), skill, percent, mode)
	if turns == 0 {
		return false, true
	}
	draw, ok := t.draw(0, 9999)
	if !ok || draw >= threshold {
		return false, ok
	}
	t.statusNotice(target, 701+int32(ailment)*2, duration)
	if skill > 0 {
		t.statusNotice(target, 702, turns)
	}
	if ailment == 5 {
		return t.sealTarget(target, turns, false)
	}
	t.effectsEntry(target).Fields[65+ailment] = turns
	return true, true
}

func (e *BattleEntry) afflicted() bool {
	for _, n := range e.Fields[65:71] {
		if n > 0 {
			return true
		}
	}
	return false
}

func (t battleTargets) statusSkill(pos int, rules BattleRules) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	paid, ok := t.chargeSkill(pos)
	if !ok || !paid {
		return ok
	}
	targets, ok := t.selectTargets(pos, int(cmd.Target), true)
	if !ok || len(targets) == 0 {
		return ok
	}
	tech := inputTech(t.data.Skills, cmd.Tech)
	if tech == nil {
		return true
	}
	override, ok := t.magicOption(a, "MD:", -1)
	if !ok {
		return false
	}
	if override == 255 {
		override, ok = t.draw(0, 5)
		if !ok {
			return false
		}
	}
	effect, ok := t.magicOption(a, "SK:", -1)
	if !ok {
		return false
	}
	if effect < 0 {
		effect = tech.Fields[2]
	}
	code := statusCode(effect, override, tech.Fields[3])
	cost, ok := t.skillCost(a)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|", code, uint32(cost), uint32(t.Animation), pos)) {
		return false
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		v, _ := a.view(t.data.Enemies)
		return t.blockedSpell(v.Name)
	}
	blocked, ok := t.barrier(pos, targets[0])
	if !ok || blocked {
		return ok
	}
	t.skillFame(a, 80, 10)
	opts := supportOptions{t: t, actor: a, tech: tech}
	var rate, duration, scratch int32
	if !opts.read("SR:", &rate) || !opts.read("CH:", &duration) {
		return false
	}
	ailment := int(override)
	if ailment < 0 && effect >= 32 && effect < 50 {
		ailment = int(effect-32) % 6
	}
	for _, target := range targets {
		_, d := t.actorAt(target)
		if d == nil {
			return false
		}
		var flags uint32
		if d.TypeState == 2 {
			flags = 0x10000000
		} else if ailment >= 0 && !t.effectsEntry(target).afflicted() {
			hit, valid := t.inflict(target, ailment, rate, duration, rules.StatusResistanceMode, &scratch)
			if !valid {
				return false
			}
			if hit {
				flags = 0x80000
			}
		}
		if !t.Output.Append(fmt.Sprintf("%X|f%X|", target, flags)) {
			return false
		}
	}
	return t.Output.Append("FF|")
}
