package game

import (
	"fmt"
	"strings"
)

func (a *BattleActor) sabotageSlot(draw int32) int {
	for i := 0; i < 199; i++ {
		if a.battleItem(i&7) == nil {
			continue
		}
		draw--
		if draw < 0 {
			return i & 7
		}
	}
	return -1
}

func (t battleTargets) sabotageBreak(d *BattleActor, slot int) (string, bool) {
	item := d.battleItem(slot)
	if item.Fields[4]&0x10 != 0 {
		return "", true
	}
	protected, ok := t.protectEquipment(d, item)
	if !ok || protected {
		return "", ok
	}
	v, _ := d.view(t.data.Enemies)
	name := v.Name
	if d.Pet != nil {
		name = d.Pet.Text[0]
	}
	msg := strings.Replace(t.notices.Messages[357], "%s", name[:min(32, len(name))], 1)
	msg = "CHT|14|4|3|0|" + strings.Replace(msg, "%s", wearName(item), 1)
	old := item.Fields[65]
	item.Fields[65] = 0
	if item.Fields[4]&0x20 == 0 && !t.removeBroken(d, slot) {
		item.Fields[65] = old
		return "", false
	}
	if item.Fields[3] == 7 {
		for i := range d.Commands {
			cmd := &d.Commands[i]
			if cmd.Action == 43 {
				cmd.Action, cmd.Tech = 0, -1
			}
		}
	}
	return msg, true
}

func (t battleTargets) sabotageAppearance(d *BattleActor) bool {
	frame, mount := d.Enemy.Image, int32(0)
	if d.Player != nil {
		frame = d.Player.State.BaseBaseImageNumber
	} else if d.Pet != nil {
		frame = d.Pet.Fields[2]
	}
	if d.Mount != nil {
		v, _ := d.Mount.view(t.data.Enemies)
		mount = v.Image
	}
	h := d.headEffects(t.data, t.notices.HeadMode)
	if !t.Output.Append(fmt.Sprintf("%X|%X|%X|", uint32(frame), uint32(mount), uint32(h[0]))) {
		return false
	}
	return t.notices.HeadMode != 2 || t.Output.Append(fmt.Sprintf("%X|%X|%X|%X|%X|", uint32(h[1]), t.data.Appearance.Gear[h[1]], uint32(h[0]), uint32(h[2]), t.data.Appearance.Gear[h[2]]))
}

func (t battleTargets) sabotage(pos int, rules BattleRules) bool {
	_, a := t.actorAt(pos)
	draw, ok := t.draw(1, 20)
	if !ok {
		return false
	}
	targets, ok := t.selectTargets(pos, int(a.Commands[0].Target), true)
	if !ok || len(targets) == 0 {
		return ok
	}
	target := targets[0]
	e := t.AtPosition(target)
	if e == nil {
		return true
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	d := &e.Actor
	flags, amount := 1, 0
	appearance := false
	var msg string
	if slot := d.sabotageSlot(draw); slot >= 0 {
		rate, valid := t.strikeOption(a, "SR:", 1)
		if !valid {
			return false
		}
		roll, valid := t.draw(0, 99)
		if !valid {
			return false
		}
		if roll < rate {
			kind := d.battleItem(slot).Fields[3]
			flags, amount = 0x2000001, 10
			// The startup equipment type mask is empty without Lua registration.
			appearance = kind == 55
			msg, ok = t.sabotageBreak(d, slot)
			if !ok {
				return false
			}
		}
	}
	if !t.Output.Append(fmt.Sprintf("d%X|f%X|%X|", target, flags, amount)) || appearance && !t.sabotageAppearance(d) {
		return false
	}
	rules.MaxCounter = 10
	s := strikeContext{battleTargets: t, rules: rules, factor: 1, secondary: 1}
	if _, ok = s.counters(target, pos); !ok || !t.Output.Append("FF|"+msg) || amount != 0 && !t.equipmentSnapshot(d) {
		return false
	}
	_, ok = t.paySkill(pos)
	return ok
}
