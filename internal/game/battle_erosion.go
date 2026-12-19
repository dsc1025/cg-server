package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) erode(a, d *BattleActor) (int, bool) {
	if d.Player == nil {
		return 1, true
	}
	if d.TypeState != 0 {
		return 0x10000001, true
	}
	var mask uint8
	for slot, item := range d.Player.Items[:min(8, len(d.Player.Items))] {
		if item != nil && item.Usable(d.Player, nil, t.data.Skills) {
			mask |= 1 << slot
		}
	}
	if mask == 0 {
		return 1, true
	}
	rate, ok := t.strikeOption(a, "SR:", 1)
	if !ok {
		return 0, false
	}
	draw, ok := t.draw(0, 99)
	if !ok || draw >= rate {
		return 1, ok
	}
	for slot := 0; slot < 8; slot++ {
		if mask&(1<<slot) == 0 {
			continue
		}
		f := &d.Player.Items[slot].Fields
		if f[65] > 0 {
			f[71], f[65] = f[65], max(1, f[65]-10)
		}
	}
	return 0x80001, true
}

func (t battleTargets) erosion(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	targets, ok := t.selectTargets(pos, int(cmd.Target), true)
	if !ok {
		return false
	}
	cost, ok := t.skillCost(a)
	if !ok || !t.Output.Append(fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|a%X|", uint32(cmd.Tech), uint32(cost), pos)) {
		return false
	}
	var changed []int
	for _, target := range targets {
		e, d := t.actorAt(target)
		if d == nil || d.State == 5 || !t.available(target) {
			continue
		}
		if e.Actor.Mount == d {
			d = &e.Actor
		}
		if target >= 0 && target < 20 {
			t.HitCounts[target]++
		}
		flags, valid := t.erode(a, d)
		if !valid || !t.Output.Append(fmt.Sprintf("d%X|f%X|", target, flags)) {
			return false
		}
		if flags == 0x80001 {
			changed = append(changed, target)
		}
	}
	if !t.Output.Append("FF|") {
		return false
	}
	for _, target := range changed {
		name := t.AtPosition(target).Actor.Player.State.Name
		if !t.Output.Append("CHT|14|4|3|0|"+strings.Replace(t.notices.Messages[759], "%s", name, 1)) || !t.equipmentAftermath(pos, target) {
			return false
		}
	}
	_, ok = t.paySkill(pos)
	return ok
}
