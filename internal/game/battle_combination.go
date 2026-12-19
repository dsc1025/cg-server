package game

import "github.com/dsc1025/cg-server/internal/resource"

func (b *BattleRuntime) actorAt(position int) (*BattleEntry, *BattleActor) {
	e := b.AtPosition(position)
	if e == nil {
		return nil, nil
	}
	if e.Actor.Mount != nil {
		return e, e.Actor.Mount
	}
	return e, &e.Actor
}

func (b *BattleRuntime) blocked(e *BattleEntry) bool {
	if e.Fields[4] != 1 {
		return false
	}
	for side := range b.Roster {
		for i := range b.Roster[side] {
			if &b.Roster[side][i] != e {
				continue
			}
			pair := i - 5
			if i < 5 {
				pair = i + 5
			}
			a := &b.Roster[side][pair].Actor
			_, flags := a.view(nil)
			return a.Number >= 0 && flags&1 == 0
		}
	}
	return false
}

func (b *BattleRuntime) Reachable(position, target int, defs *resource.Enemies) bool {
	from, a := b.actorAt(position)
	to, _ := b.actorAt(target)
	if from == nil || to == nil {
		return false
	}
	v, _ := a.view(defs)
	cmd := a.Commands[0]
	if v.Ranged(cmd.Action, cmd.Tech) {
		return true
	}
	if (target < 10) == (position < 10 || position == 50) {
		return true
	}
	if uint32(from.Fields[4]) > 1 || uint32(to.Fields[4]) > 1 {
		return false
	}
	if !b.blocked(from) || !b.blocked(to) {
		return true
	}
	v, _ = from.Actor.view(defs)
	cmd = from.Actor.Commands[0]
	return v.Ranged(cmd.Action, cmd.Tech)
}

func (b *BattleRuntime) combinations(defs *resource.Enemies) bool {
	var selected [20]int
	var joined [20]bool
	candidate, firstPos, group := -1, -1, 1
	var firstTarget int32
	for i := range b.Order {
		step := &b.Order[i]
		step.Combination = 0
		if step.Position == 50 || step.Position == 51 {
			candidate = -1
			continue
		}
		pos := step.Side*10 + step.Position
		if pos < 0 || pos >= 20 {
			return false
		}
		e, a := b.actorAt(pos)
		if a == nil || a.Number != step.Number {
			return false
		}
		v, _ := a.view(defs)
		current := e
		if a != &e.Actor {
			current = &b.Roster[step.Side][step.Position%5+5]
		}
		ready := v.HP > 0 && current.Fields[66] < 1 && current.Fields[67] < 1
		active := current.Fields[69] < 1 && current.Fields[58] == 0
		ranged := v.Ranged(a.Commands[0].Action, a.Commands[0].Tech)
		index := min(selected[pos], 1)
		selected[pos] = index + 1
		cmd := &a.Commands[index]
		reachable := b.Reachable(pos, int(cmd.Target), defs)
		if candidate >= 0 {
			if cmd.Action == 4 && cmd.Target == firstTarget && !ranged && firstPos/10 == step.Side && ready && !joined[pos] && active && reachable {
				_, first := b.actorAt(firstPos)
				first.Commands[selected[firstPos]-1].Action = 11
				cmd.Action = 11
				joined[pos] = true
				step.Combination, b.Order[candidate].Combination = group, group
				continue
			}
			joined = [20]bool{}
		}
		candidate = -1
		if cmd.Action == 4 && ready && !ranged {
			draw, ok := b.draw(1, 100)
			if !ok {
				return false
			}
			if draw < 51 && reachable && active {
				group++
				joined[pos] = true
				candidate, firstPos, firstTarget = i, pos, cmd.Target
			}
		}
	}
	return true
}
