package game

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/resource"
	"time"
)

type queuedBattleAction struct {
	number  int
	command resource.Command
}

func (t battleTargets) dispatchQueued(rules BattleRules, now time.Time) error {
	if len(t.queued) == 0 {
		return nil
	}
	defer func() { t.queued = t.queued[:0] }()
	var first error
	for i := 0; i < len(t.queued); i++ {
		if len(t.queued) > 20 {
			return fmt.Errorf("battle command queue full")
		}
		action := t.queued[i]
		pos := t.positionOf(action.number)
		_, a := t.actorAt(pos)
		if a == nil || a.Number != action.number {
			return fmt.Errorf("missing queued battle actor %d", action.number)
		}
		saved := a.Commands[0]
		a.Commands[0] = action.command
		err := t.dispatchCommand(pos, rules, now)
		if a.Number == action.number {
			a.Commands[0] = saved
		}
		if first == nil {
			first = err
		}
	}
	return first
}

func (t battleTargets) dispatchCommand(pos int, rules BattleRules, now time.Time) error {
	b, d := t.BattleRuntime, t.data
	e, a := b.actorAt(pos)
	if a == nil {
		return nil
	}
	v, _ := a.view(d.Enemies)
	switch a.Commands[0].Action {
	case 0, 5, 8, 10, 11, 12, 13, 15, 19, 20, 21, 37, 40, 42, 43, 44, 61, 62, 63, 65, 2502, 8000:
	case 2505:
		if !t.substitute(pos, a) {
			return fmt.Errorf("battle substitute failed at %d", pos)
		}
	case 3000:
		if !t.toggleTreatment(pos, a, a.Commands[0].Target != 0) {
			return fmt.Errorf("battle treatment failed at %d", pos)
		}
	case 2508:
		if !t.riderBreak(pos, rules) {
			return fmt.Errorf("battle rider break failed at %d", pos)
		}
	case 2507:
		if !t.mountCommand(pos, e) {
			return fmt.Errorf("battle riding change failed at %d", pos)
		}
	case 2504:
		if pos < 20 {
			e.Fields[48] = max(0, e.Fields[48]-1)
		}
	case 1:
		if b.notices.Guard != nil {
			b.notices.Guard(v.Name, pos)
		}
		if !b.Output.Append(fmt.Sprintf("bg|%x|", pos)) {
			return fmt.Errorf("battle guard output full")
		}
	case 2:
		if !b.swapRows(pos, false) {
			return fmt.Errorf("battle row change failed at %d", pos)
		}
	case 3:
		if a.Player == nil || b.notices.Hands == nil {
			return fmt.Errorf("battle equipment unavailable at %d", pos)
		}
		emit, changed, ok := b.notices.Hands(a.Number, int(a.Commands[0].Target))
		if !ok {
			return fmt.Errorf("battle equipment move failed at %d", pos)
		}
		if changed {
			if _, valid := b.modifiers(a, d); !valid {
				return fmt.Errorf("battle equipment modifiers failed at %d", pos)
			}
		}
		if emit {
			current, _ := a.view(d.Enemies)
			if !b.Output.Append(fmt.Sprintf("EQU|%X|%X|%X|", pos, uint32(current.Image), uint32(a.Player.State.BaseImageNumber))) {
				return fmt.Errorf("battle equipment output full")
			}
			if b.notices.HandsMessage != nil {
				b.notices.HandsMessage(v.Name[:min(32, len(v.Name))])
			}
		}
	case 4, 41:
		if !b.targets(d).normalAttack(pos, rules) {
			return fmt.Errorf("battle physical attack failed at %d", pos)
		}
	case 16, 17, 18, 22, 23, 24, 25, 27, 28, 32, 33, 74, 76, 77, 80, 2500, 2501, 2503, 2506, 4000, 4001, 4002, 4003:
		if !b.targets(d).physicalSkill(pos, rules) {
			return fmt.Errorf("battle physical skill failed at %d", pos)
		}
	case 7:
		if !b.targets(d).changePet(pos) {
			return fmt.Errorf("battle pet change failed at %d", pos)
		}
	case 9:
		if !b.targets(d).battleItemAction(pos, rules) {
			return fmt.Errorf("battle item failed at %d", pos)
		}
	case 26, 34, 73:
		if !t.deathSkill(pos) {
			return fmt.Errorf("battle death skill failed at %d", pos)
		}
	case 29, 39:
		if !b.targets(d).chanceSkill(pos) {
			return fmt.Errorf("battle chance failed at %d", pos)
		}
	case 30, 31:
		if !b.targets(d).aidSkill(pos, rules) {
			return fmt.Errorf("battle aid failed at %d", pos)
		}
	case 36, 67, 68, 69, 70, 71, 72, 83:
		if !b.targets(d).modifierSkill(pos) {
			return fmt.Errorf("battle modifier failed at %d", pos)
		}
	case 51, 52, 53, 54, 55, 56, 57:
		if !b.targets(d).supportSkill(pos) {
			return fmt.Errorf("battle support failed at %d", pos)
		}
	case 58, 59:
		if !b.targets(d).fieldSkill(pos) {
			return fmt.Errorf("battle field failed at %d", pos)
		}
	case 35, 64:
		if !t.theftSkill(pos, rules) {
			return fmt.Errorf("battle theft failed at %d", pos)
		}
	case 66:
		if !b.targets(d).randomSkill(pos) {
			return fmt.Errorf("battle random effect failed at %d", pos)
		}
	case 78, 79, 82:
		if !t.sacrificeSkill(pos) {
			return fmt.Errorf("battle sacrifice failed at %d", pos)
		}
	case 75:
		if !b.targets(d).sabotage(pos, rules) {
			return fmt.Errorf("battle sabotage failed at %d", pos)
		}
	case 2600:
		if !b.targets(d).erosion(pos) {
			return fmt.Errorf("battle erosion failed at %d", pos)
		}
	case 2601:
		if !b.targets(d).banish(pos) {
			return fmt.Errorf("battle banish failed at %d", pos)
		}
	case 2602:
		if !b.targets(d).barrierSkill(pos) {
			return fmt.Errorf("battle barrier failed at %d", pos)
		}
	case 48:
		if !b.targets(d).statusSkill(pos, rules) {
			return fmt.Errorf("battle status skill failed at %d", pos)
		}
	case 49:
		if !b.targets(d).cureSkill(pos) {
			return fmt.Errorf("battle cure failed at %d", pos)
		}
	case 50:
		if !b.targets(d).reviveSkill(pos) {
			return fmt.Errorf("battle revival failed at %d", pos)
		}
	case 45, 60:
		if !b.targets(d).healSkill(pos) {
			return fmt.Errorf("battle healing failed at %d", pos)
		}
	case 46, 47, 2509:
		if !b.targets(d).castMagic(pos, rules) {
			return fmt.Errorf("battle magic failed at %d", pos)
		}
	case 6:
		if !b.escape(pos, d) {
			return fmt.Errorf("battle escape failed at %d", pos)
		}
	case 81:
		if a.Enemy.Kind == 2 && (b.notices.Summon == nil || !b.notices.Summon(pos, now)) {
			return fmt.Errorf("battle summon failed at %d", pos)
		}
	default:
		return fmt.Errorf("unsupported battle action %d", a.Commands[0].Action)
	}
	return nil
}
