package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) barrierSkill(pos int) bool {
	_, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	cmd := a.Commands[0]
	cost, ok := t.skillCost(a)
	if !ok || cost > v.FP {
		return ok
	}
	o := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, cmd.Tech), parsed: 1}
	if o.tech == nil {
		return true
	}
	low, high := int32(1), int32(1)
	if !o.read("AN:", &low) {
		return false
	}
	o.parsed = 1
	if !o.read("AM:", &high) {
		return false
	}
	if strings.Contains(o.tech.Text[2], "AM:") {
		low, ok = t.draw(low, high)
		if !ok {
			return false
		}
	}
	side := 1
	if cmd.Target == 40 {
		side = 0
	}
	cost, ok = t.skillCost(a)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|0|a%X|%X|", uint32(cmd.Tech), uint32(cost), pos, side)) {
		return false
	}
	if low != 0 {
		low++
	}
	t.barriers[side] = battleBarrier{tech: cmd.Tech, duration: low}
	_, ok = t.paySkill(pos)
	return ok
}

func (t battleTargets) cureStatus(target int, rate int32) (uint32, bool, bool) {
	draw, ok := t.draw(0, 99)
	if !ok {
		return 0, false, false
	}
	_, d := t.actorAt(target)
	success := draw < rate
	if d.TypeState == 2 {
		return 0x10000000, success, true
	}
	var flags uint32
	if success {
		e := t.effectsEntry(target)
		for i := 65; i <= 70; i++ {
			if e.Fields[i] > 0 {
				e.Fields[i] = 0
				flags = 0x80000
			}
		}
	}
	return flags, success, true
}

func (t battleTargets) cureSkill(pos int) bool {
	_, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	cmd := a.Commands[0]
	if inputTech(t.data.Skills, cmd.Tech) == nil {
		return true
	}
	cost, ok := t.skillCost(a)
	if !ok || cost > v.FP {
		return ok
	}
	targets, ok := t.selectTargets(pos, int(cmd.Target), false)
	if !ok || !t.skillHeader(pos, a) {
		return false
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		return t.blockedSpell(v.Name)
	}
	if len(targets) > 0 && t.AtPosition(targets[0]) != nil {
		blocked, valid := t.barrier(pos, targets[0])
		if !valid || blocked {
			return valid
		}
	}
	rate, ok := t.strikeOption(a, "SR:", 1)
	if !ok {
		return false
	}
	for _, target := range targets {
		_, d := t.actorAt(target)
		if d == nil {
			continue
		}
		flags, success, valid := t.cureStatus(target, rate)
		if !valid || !t.Output.Append(fmt.Sprintf("%X|f%X|", target, flags)) {
			return false
		}
		if t.notices.Cure != nil {
			view, _ := d.view(t.data.Enemies)
			t.notices.Cure(v.Name[:min(32, len(v.Name))], view.Name[:min(32, len(view.Name))], success, flags)
		}
	}
	if !t.Output.Append("FF|") {
		return false
	}
	_, ok = t.paySkill(pos)
	return ok
}
