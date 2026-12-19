package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) substitute(pos int, a *BattleActor) bool {
	l := a.Player
	if l == nil || l.State.WhichType != 1 || a.copyTurns > 0 {
		return true
	}
	cost, ok := t.skillCost(a)
	if !ok || l.State.ForcePoint < cost {
		return ok
	}
	cmd := a.Commands[0]
	targets, ok := t.selectTargets(pos, int(cmd.Target), true)
	if !ok || len(targets) == 0 {
		return ok
	}
	_, d := t.actorAt(targets[0])
	tech := inputTech(t.data.Skills, cmd.Tech)
	if d == nil || d.Player == nil || d.Player.State.WhichType != 1 || tech == nil {
		return true
	}
	opts := supportOptions{t: t, actor: a, tech: tech, parsed: cmd.Target}
	var duration, high int32
	if !opts.read("AN:", &duration) {
		return false
	}
	if strings.Contains(tech.Text[2], "AM:") {
		if !opts.read("AM:", &high) {
			return false
		}
		if duration != high {
			duration, ok = t.draw(min(duration, high), max(duration, high))
			if !ok {
				return false
			}
		}
	}
	if t.notices.Recalculate == nil {
		return false
	}
	a.copyTurns = max(2, duration-max(0, d.Player.State.Level/10-l.State.Level/10))
	l.SetBattleSubstitute(d.Player)
	if !t.notices.Recalculate(a) {
		t.ClearSubstitute(a)
		return false
	}
	cost, ok = t.skillCost(a)
	v, _ := a.view(t.data.Enemies)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|d%X|%X|", uint32(cmd.Tech), uint32(cost), pos, targets[0], uint32(v.Image))) {
		return false
	}
	_, ok = t.paySkill(pos)
	return ok && t.Output.Append("FF|")
}

func (b *BattleRuntime) ClearSubstitute(a *BattleActor) bool {
	if a.copyTurns == 0 {
		return true
	}
	a.Player.SetBattleSubstitute(nil)
	if b.notices.Recalculate == nil || !b.notices.Recalculate(a) {
		return false
	}
	a.copyTurns = 0
	return true
}

func (t battleTargets) tickSubstitute(a *BattleActor) bool {
	if a.copyTurns > 1 {
		a.copyTurns--
		return true
	}
	if !t.ClearSubstitute(a) {
		return false
	}
	if a.TypeState != 0 {
		return true
	}
	return t.Output.Append(fmt.Sprintf("SKL|s66BC|f0|i49|l1E|pFFFFFFFF|a%X|dFFFFFFFF|%X|FF|", t.positionOf(a.Number), uint32(a.Player.State.BaseImageNumber)))
}
