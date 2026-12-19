package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"time"
)

func (b *BattleRuntime) swapRows(from int, silent bool) bool {
	return b.moveRows(from, silent, false)
}

func (b *BattleRuntime) moveRows(from int, silent, randomEffect bool) bool {
	if from < 0 || from >= 20 {
		return false
	}
	e := b.AtPosition(from)
	if e == nil {
		return false
	}
	if e.Actor.Pet != nil {
		from = from/10*10 + (from+5)%10
		e = b.AtPosition(from)
		if e == nil {
			return false
		}
	}
	to := from/10*10 + (from+5)%10
	if !silent {
		var first, second, other *BattleAction
		for i := range b.Order {
			step := &b.Order[i]
			switch step.position() {
			case from:
				if first == nil {
					first = step
				} else {
					second = step
				}
			case to:
				other = step
			}
		}
		if first == nil {
			return false
		}
		if other != nil {
			first.Position, other.Position = other.Position, first.Position
			first.RowChanged, other.RowChanged = other.RowChanged, first.RowChanged
		} else if second != nil {
			first.Position, second.Position = to%10, to%10
		} else {
			first.Position = to % 10
			first.RowChanged = !first.RowChanged
		}
	}
	other := b.AtPosition(to)
	src, dst := from, to
	if randomEffect {
		src, dst = from%10, to%10
	}
	if other == nil {
		b.HitCounts[dst] = b.HitCounts[src]
		e.Fields[0], e.Fields[4] = int32(to%10), 1-e.Fields[4]
	} else {
		b.HitCounts[src], b.HitCounts[dst] = b.HitCounts[dst], b.HitCounts[src]
		e.Fields[0], other.Fields[0] = other.Fields[0], e.Fields[0]
		e.Fields[4], other.Fields[4] = other.Fields[4], e.Fields[4]
	}
	if b.notices.PositionChanged != nil {
		b.notices.PositionChanged(e.Actor.Number)
	}
	return silent || randomEffect || b.Output.Append(fmt.Sprintf("POS|%X|", from))
}

func (b *BattleRuntime) remaining(side int) int {
	count := 0
	for i := 0; i < 10; i++ {
		a := &b.Roster[side][i].Actor
		if a.Number < 0 || a.Pet != nil || a.State == 6 {
			continue
		}
		_, flags := a.view(nil)
		if flags&1 == 0 {
			count++
		}
	}
	return count
}

func (b *BattleRuntime) Executing() bool { return b.executing }

func (b *BattleRuntime) ExecuteTurn(now int32, d *resource.Data, rules BattleRules) error {
	return b.ExecuteTurnAt(time.Unix(int64(now), 0), d, rules)
}

func (b *BattleRuntime) ExecuteTurnAt(now time.Time, d *resource.Data, rules BattleRules) error {
	if !b.initialized || b.executing || b.executed && b.executedRound == b.Round {
		return fmt.Errorf("battle %d round %d is not ready", b.Number, b.Round)
	}
	if rules.fame.low > rules.fame.high {
		return fmt.Errorf("invalid battle fame bounds")
	}
	b.fame = rules.fame
	b.executing = true
	defer func() { b.executing = false }()
	defer b.releaseGuardians()
	b.Now = int32(now.Unix())
	if !b.prepareOrderAt(now, d, rules, nil) {
		return fmt.Errorf("battle %d order preparation failed", b.Number)
	}
	b.executed, b.executedRound = true, b.Round
	next := 0
	for i, step := range b.Order {
		if i < next {
			continue
		}
		b.HitCounts = [20]int32{}
		b.modifierPositions = b.modifierPositions[:0]
		pos := step.position()
		if live := b.Entry(step.Number); live != nil && pos < 20 {
			pos = int(live.Fields[1]*10 + live.Fields[0])
		}
		e, a := b.actorAt(pos)
		if a == nil || a.Number != step.Number {
			continue
		}
		v, flags := a.view(d.Enemies)
		if a.State != 3 || flags&1 != 0 || a.ActionFlags&1 != 0 {
			continue
		}
		if step.SideFlags&1 != 0 {
			a.Commands[0].Action = 0
			continue
		}
		if !b.targets(d).prepareTarget(pos, step.Side, e, a) {
			return fmt.Errorf("battle target preparation failed at %d", pos)
		}
		ready, valid := b.targets(d).tickStatus(pos, rules)
		if !valid {
			return fmt.Errorf("battle status tick failed at %d", pos)
		}
		if !ready {
			if !b.flush() {
				break
			}
			continue
		}
		if a.Commands[0].Action == 11 && !b.targets(d).combinationReady(i, pos) {
			return fmt.Errorf("battle combination preparation failed at %d", pos)
		}
		if a.Pet != nil {
			_, left, ok := b.targets(d).obedience(pos, false)
			if !ok {
				return fmt.Errorf("battle obedience failed at %d", pos)
			}
			if left {
				if !b.flush() {
					break
				}
				continue
			}
		}
		if !b.actionTalk(e, 3, d) {
			return fmt.Errorf("battle opening action talk failed at %d", pos)
		}
		for side := range b.Roster {
			for slot := 0; slot < 10; slot++ {
				b.Roster[side][slot].Fields[42] = 0
			}
		}
		b.coverPosition = -1
		b.prepareWeapon(a, v.Weapon, d.Skills)
		if err := b.targets(d).dispatchQueued(rules, now); err != nil {
			return err
		}
		if v.Kind == 70 && !b.guardianAppearance(pos, e, d) {
			return fmt.Errorf("guardian appearance failed at %d", pos)
		}
		action := a.Commands[0].Action
		if action == 11 {
			var ok bool
			next, ok = b.targets(d).combinedAttack(i, pos, rules)
			if !ok {
				return fmt.Errorf("battle combination failed at %d", pos)
			}
		} else if err := b.targets(d).dispatchCommand(pos, rules, now); err != nil {
			return err
		}
		if err := b.targets(d).dispatchQueued(rules, now); err != nil {
			return err
		}
		if v.Kind == 70 {
			if !b.Output.Append(fmt.Sprintf("GMN|m%X|0|", pos)) {
				return fmt.Errorf("guardian departure failed")
			}
			b.releaseGuardian(step.Side)
		} else if a.Number == step.Number && !b.actionTalk(e, 4, d) {
			return fmt.Errorf("battle closing action talk failed at %d", pos)
		}
		if !b.targets(d).cleanupRiding(false) {
			return fmt.Errorf("battle riding cleanup failed at %d", pos)
		}
		if !b.targets(d).finishTreatment(pos, action) {
			return fmt.Errorf("battle fever charge failed at %d", pos)
		}
		if !b.Output.Append(string(b.Deferred)) {
			return fmt.Errorf("battle deferred output full")
		}
		b.Deferred = b.Deferred[:0]
		if !b.flushSkillUpdates() {
			return fmt.Errorf("battle skill updates full")
		}
		if v.Kind != 70 && a.Number == step.Number {
			b.modifierPositions = append(b.modifierPositions, b.targets(d).positionOf(a.Number))
		}
		if a.Commands[0].Action != 66 {
			for _, p := range b.modifierPositions {
				entry := b.AtPosition(p)
				if entry == nil {
					break
				}
				if p >= 20 || entry.Fields[44] < 1 {
					continue
				}
				entry.Fields[44]--
				if entry.Fields[44] == 0 && !b.Output.Append(fmt.Sprintf("PDN|%X|", p)) {
					return fmt.Errorf("battle factor expiry failed at %d", p)
				}
			}
		}
		for _, p := range b.modifierPositions {
			if !b.tickModifier(p) {
				return fmt.Errorf("battle modifier expiry failed at %d", p)
			}
		}
		defeat, victory := b.remaining(0) == 0, b.remaining(1) == 0
		wave := !defeat && victory && b.NextWave != -1
		stop := defeat || victory && !wave
		if stop {
			if !b.Output.Append("END|") {
				return fmt.Errorf("battle end output full")
			}
		} else if wave && !b.clearWave() {
			return fmt.Errorf("battle wave cleanup failed")
		}
		if !stop && v.Kind != 70 && a.Number == step.Number && a.State != 6 && !b.promote(i, step.Side*10+int(e.Fields[0]), a, d, false) {
			return fmt.Errorf("battle secondary action failed at %d", pos)
		}
		if !b.flush() || stop || wave {
			break
		}
	}
	if !b.targets(d).cleanupRiding(true) {
		return fmt.Errorf("battle riding expiry failed")
	}
	disabled, ok := b.targets(d).endTreatments()
	if !ok {
		return fmt.Errorf("battle treatment expiry failed")
	}
	if !disabled && !b.sideTalk(2, d) {
		return fmt.Errorf("battle closing talk failed")
	}
	b.flush()
	if b.notices.Deliver != nil {
		text := string(b.Transcript)
		for _, number := range b.Players {
			if e := b.Entry(number); e != nil && e.Actor.State != 5 {
				b.notices.Deliver(number, text)
			}
		}
	}
	for side := range b.SideFlags {
		b.SideFlags[side] &^= 1
	}
	return nil
}
