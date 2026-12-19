package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"time"
)

func (b *BattleRuntime) PrepareOrder(d *resource.Data, rules BattleRules, override *int8) bool {
	return b.prepareOrderAt(time.Unix(int64(b.Now), 0), d, rules, override)
}

func (b *BattleRuntime) prepareOrderAt(now time.Time, d *resource.Data, rules BattleRules, override *int8) bool {
	if !b.CollectOrder(d, rules, override) || !b.collectGuardians(now, d, rules) {
		return false
	}
	b.queued = b.queued[:0]
	b.skillUpdates = b.skillUpdates[:0]
	if !b.targets(d).ridingExperience() {
		return false
	}
	b.Output = append(b.Output[:0], "M|"...)
	b.Deferred = b.Deferred[:0]
	b.Transcript = b.Transcript[:0]
	if !b.sideTalk(1, d) || !b.SortOrder() || !b.combinations(d.Enemies) {
		return false
	}
	for i, step := range b.Order {
		if step.Secondary {
			continue
		}
		_, a := b.actorAt(step.position())
		if a == nil || a.Number != step.Number {
			return false
		}
		_, flags := a.view(d.Enemies)
		if flags&1 != 0 {
			continue
		}
		if step.SideFlags&1 != 0 {
			a.Commands[0].Action = 0
		}
		count, ok := b.modifiers(a, d)
		if !ok || !b.targets(d).passiveCost(step.position(), a) {
			return false
		}
		*b.AttackCount(i) = count
	}
	b.PositionCounts = [20]int32{}
	return true
}

func (b *BattleRuntime) promote(index, position int, a *BattleActor, d *resource.Data, clearTarget bool) bool {
	if a.Commands[1].Action == -1 || a.Pet != nil && a.Commands[0].Action != 2507 && b.Entry(a.Number) != nil {
		return true
	}
	if !b.Output.Append(fmt.Sprintf("ACT|%X|", position)) {
		return false
	}
	a.Commands[0], a.Commands[1] = a.Commands[1], resource.Command{Action: -1, Target: -1, Tech: -1}
	if clearTarget {
		a.Commands[0].Target = 0
	}
	a.Cost = -1
	a.SelectedSuit[0], a.SelectedSuit[1] = a.SelectedSuit[1], -1
	a.OriginalTech[0], a.OriginalTech[1] = a.OriginalTech[1], -1
	if a.Enemy.Kind == 2 && !b.EnemyCommands(position, d) {
		return false
	}
	if a.Spawn != nil && a.Spawn.BattleEnemy != nil {
		a.Values, a.Counter = a.Spawn.Values, a.Spawn.baseCounter
	} else if recalc := b.notices.Recalculate; recalc != nil && (a.Player != nil || a.Pet != nil) && !recalc(a) {
		return false
	}
	count, ok := b.modifiers(a, d)
	if !ok || !b.targets(d).passiveCost(position, a) {
		return false
	}
	for i := index + 1; i < len(b.Order); i++ {
		if b.Order[i].Number == a.Number {
			*b.AttackCount(i) = count
			break
		}
	}
	return true
}

func (b *BattleRuntime) flush() bool {
	if len(b.Output)+len(b.Transcript) >= 0x3fff {
		return false
	}
	b.Transcript = append(b.Transcript, b.Output...)
	b.Output = b.Output[:0]
	return true
}
