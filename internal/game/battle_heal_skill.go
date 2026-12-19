package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) skillHeader(pos int, a *BattleActor) bool {
	cost, ok := t.skillCost(a)
	return ok && t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|%X|a%X|", uint32(a.Commands[0].Tech), uint32(cost), uint32(t.Animation), pos))
}

func (t battleTargets) blockedSpell(name string) bool {
	return t.Output.Append("FF|CHT|14|4|3|0|" + strings.Replace(t.notices.Messages[740], "%s", name[:min(32, len(name))], 1))
}

func (t battleTargets) percentHeal(pos int, base, bonus int32) bool {
	_, actor := t.actorAt(pos)
	v, _ := actor.view(t.data.Enemies)
	rate := float32(float64(base) * .01)
	amount := speedInt(float32(v.MaxHP) * rate)
	if actor.riding != nil {
		n, ok := t.draw(0, 99)
		if !ok {
			return false
		}
		if n < 50 {
			amount = max((v.MaxHP+10)/20, speedInt(float32(actor.riding.limit[0])*rate))
		}
	}
	amount += bonus
	t.healHP(pos, amount)
	if amount < 0 {
		amount = -amount
	}
	return t.Output.Append(fmt.Sprintf("d%X|", uint32(amount)))
}

func (t battleTargets) healSkill(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return ok
	}
	target := int(cmd.Target)
	var base int32
	if cmd.Action == 60 {
		tech := inputTech(t.data.Skills, cmd.Tech)
		if tech == nil {
			return true
		}
		target = pos
		base, ok = t.strikeOption(a, "D1:", 0)
		if ok && strings.Contains(tech.Text[2], "D2:") {
			var high int32
			high, ok = t.strikeOption(a, "D2:", base)
			if ok {
				base, ok = t.draw(base, high)
			}
		}
	} else {
		base, ok = t.magicOption(a, "AR:", 0)
	}
	if !ok {
		return false
	}
	bonus, ok := t.magicOption(a, "AF:", 0)
	if !ok {
		return false
	}
	if _, ok = t.paySkill(pos); !ok {
		return false
	}
	targets, ok := t.selectTargets(pos, target, false)
	if !ok || len(targets) == 0 {
		return ok
	}
	if cmd.Action == 45 {
		t.checkTargetFame(a, targets[0], true)
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	if cmd.Action == 60 {
		return t.percentHeal(pos, base, bonus)
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		return t.blockedSpell(v.Name)
	}
	blocked, ok := t.barrier(pos, targets[0])
	if !ok || blocked {
		return ok
	}
	t.targetFame(a, targets[0], 60, 10, true)
	_, ok = t.healGroup(pos, targets, true, false, base, bonus)
	return ok
}
