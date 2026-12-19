package game

import "fmt"

func (t battleTargets) theftCounter(target, pos int, rules BattleRules) bool {
	trigger, ok := t.counterTrigger(target, pos)
	if !ok || !trigger {
		return ok
	}
	s := strikeContext{battleTargets: t, rules: rules, factor: 1, secondary: t.AtPosition(target).secondaryFactor()}
	_, ok = s.attackOnce(target, pos, 2, true)
	return ok
}

func (t battleTargets) theftChat(id int32, args ...any) bool {
	format := t.notices.Messages[id]
	if format == "" {
		return true
	}
	message := fmt.Sprintf(format, args...)
	return len(message) < 256 && t.Deferred.Append(message)
}

func theftEquipment(a *BattleActor) bool {
	for slot := 0; slot < 8; slot++ {
		if item := a.battleItem(slot); item != nil && item.Enabled && item.Fields[45] == 9 && item.Fields[65] > 0 {
			return true
		}
	}
	return false
}

func extortRate(a *BattleActor, grade, level int32) int32 {
	if level/10 >= grade || theftEquipment(a) {
		return 0
	}
	return min(96, 48+8*min(grade, max(0, grade-level/10-1)))
}

func (t battleTargets) theftSkill(pos int, rules BattleRules) bool {
	_, a := t.actorAt(pos)
	if a == nil || a.Player == nil {
		return true
	}
	cmd := a.Commands[0]
	cost, ok := t.skillCost(a)
	if !ok || cost > a.Player.State.ForcePoint || cmd.Action == 35 && uint32(cmd.Target) >= 20 {
		return ok
	}
	targets, ok := t.selectTargets(pos, int(cmd.Target), true)
	if !ok || len(targets) == 0 {
		return ok
	}
	target := targets[0]
	_, d := t.actorAt(target)
	tech := inputTech(t.data.Skills, cmd.Tech)
	limit := int32(10)
	if cmd.Action == 64 {
		limit = rules.Magic.maxLevel
	}
	if d == nil || d.Enemy.Kind != 2 || tech == nil || tech.Fields[3] < 1 || tech.Fields[3] > limit {
		return true
	}
	if !t.skillHeader(pos, a) || !t.Deferred.Append("CHT|14|4|3|0|") {
		return false
	}
	if cmd.Action == 64 {
		return t.steal(pos, target, a, d, tech.Fields[3], tech.Text[2], rules)
	}
	return t.extort(pos, target, a, d, tech.Fields[3], rules)
}

func (t battleTargets) extort(pos, target int, a, d *BattleActor, grade int32, rules BattleRules) bool {
	source, name := a.Player.State.Name, d.Enemy.Name
	source, name = source[:min(len(source), 32)], name[:min(len(name), 32)]
	var flags uint32
	if d.extorted {
		if !t.theftChat(749, name) {
			return false
		}
	} else {
		rate := extortRate(a, grade, d.Enemy.Level)
		draw, ok := t.draw(0, 99)
		if !ok {
			return false
		}
		if draw < rate {
			t.targetFame(a, target, 120, 15, false)
			a.Player.State.Gold += d.Enemy.Level
			d.extorted = true
			flags = 0x80000
			if !t.theftChat(751, source, name, d.Enemy.Level) {
				return false
			}
		} else {
			if !t.theftCounter(target, pos, rules) {
				return false
			}
			if rate == 0 {
				if !t.theftChat(748, source) {
					return false
				}
			} else if !t.theftChat(752, source, name) {
				return false
			}
		}
	}
	if !t.Output.Append(fmt.Sprintf("d%X|f%X|A|FF|", target, flags)) {
		return false
	}
	_, ok := t.paySkill(pos)
	return ok
}
