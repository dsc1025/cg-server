package game

import (
	"strings"

	"github.com/dsc1025/cg-server/internal/resource"
)

type BattleInput struct {
	Page, Maximum int
	Command       string
}

type BattleSubmission struct {
	WorkFailure       *resource.Skill
	Notify, Violation bool
}

func (b *BattleRuntime) ReadyMask() uint32 {
	var mask uint32
	for side := range b.Roster {
		for slot := 0; slot < 10; slot++ {
			e := &b.Roster[side][slot]
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			if a.Mount != nil {
				a = a.Mount
			}
			if a.State != 3 && a.Enemy.Kind != 2 {
				continue
			}
			pos := slot
			if int(e.Fields[0]) != slot {
				pos = (slot + 5) % 10
			}
			mask |= 1 << (side*10 + pos)
		}
	}
	return mask
}

// The command payload uses hexadecimal fields, independently of the outer packet encoding.
func commandHex(s string) (int32, string, bool) {
	s = strings.TrimLeft(s, " \t\r\n\v\f")
	neg := strings.HasPrefix(s, "-")
	if neg || strings.HasPrefix(s, "+") {
		s = s[1:]
	}
	if strings.HasPrefix(s, "0x") || strings.HasPrefix(s, "0X") {
		s = s[2:]
	}
	var n uint32
	i := 0
	for ; i < len(s); i++ {
		c := s[i]
		var v byte
		switch {
		case c >= '0' && c <= '9':
			v = c - '0'
		case c >= 'A' && c <= 'F':
			v = c - 'A' + 10
		case c >= 'a' && c <= 'f':
			v = c - 'a' + 10
		default:
			goto done
		}
		n = n*16 + uint32(v)
	}
done:
	if i == 0 {
		return -1, "", false
	}
	if neg {
		n = -n
	}
	return int32(n), s[i:], true
}

func battleArgs(command string) (out [3]int32, count int) {
	out = [3]int32{-1, -1, -1}
	if len(command) < 2 || command[1] != '|' {
		return
	}
	rest := command[2:]
	for i := range out {
		n, tail, ok := commandHex(rest)
		if !ok {
			break
		}
		out[i] = n
		count++
		if len(tail) == 0 || tail[0] != '|' {
			break
		}
		rest = tail[1:]
	}
	return
}

func battleTarget(target int32, flags uint32) bool {
	switch {
	case target == 42:
		return flags&0x200 != 0
	case target == 40 || target == 41:
		return flags&0x100 != 0
	case target >= 20 && target < 40:
		return flags&0x80 != 0
	}
	return true
}

func (b *BattleRuntime) selectedPet(e *BattleEntry) *BattleActor {
	a := &e.Actor
	if a.Player == nil {
		return nil
	}
	slot := a.Player.State.DefaultPet
	if uint32(slot) >= 5 {
		return nil
	}
	pet := a.Player.Pets[int(slot)]
	if pet == nil {
		return nil
	}
	if a.Mount != nil && a.Mount.Pet == pet && a.Mount.Owner == a.Number {
		return a.Mount
	}
	for i := 5; i < 10; i++ {
		other := &b.Roster[e.Fields[1]][i].Actor
		if other.Number >= 0 && other.Owner == a.Number && other.Pet == pet {
			return other
		}
	}
	return nil
}

func (b *BattleRuntime) Submit(number int, in BattleInput, d *resource.Data) BattleSubmission {
	var result BattleSubmission
	if !b.initialized || b.Phase > 2 || b.executing || b.executed && b.executedRound == b.Round || b.Type == 3 || d == nil {
		return result
	}
	e := b.Entry(number)
	if e == nil || e.Actor.Player == nil || e.Actor.State == 5 || e.Actor.State == 6 {
		return result
	}
	owner := &e.Actor
	l := owner.Player
	pet := b.selectedPet(e)
	if l.State.OtherFlags&0x80 != 0 {
		owner.inputToggle = !owner.inputToggle
		if owner.inputToggle && l.State.OtherFlags&0x100 == 0 {
			l.State.OtherFlags |= 0x100
			for _, a := range []*BattleActor{owner, pet} {
				if a != nil {
					a.State = 3
					a.Commands[0].Action = 0
					a.Commands[1].Action = 0
				}
			}
		}
		return result
	}
	text := in.Command
	result.Notify = true
	if text == "" {
		return result
	}
	a := owner
	mounted := a.Mount != nil
	if mounted || strings.HasPrefix(text, "W|") {
		if pet == nil {
			return BattleSubmission{}
		}
		a = pet
	}
	if a.State == 5 || a.State == 0 {
		return BattleSubmission{}
	}
	if a.State == 3 || a.Commands[1].Action != -1 {
		result.Violation = a.Commands[0].Action != -1 && !mounted && (a.Pet != nil || uint32(l.State.DefaultPet) < 5)
		return result
	}
	cmd := resource.Command{Target: -1, Tech: -1}
	args, count := battleArgs(text)
	first, second := args[0], args[1]
	if len(text) > 1 && text[1] == '|' {
		switch text[0] {
		case 'Q':
			if first == 255 || first >= 8 && int(first) < in.Maximum && first < l.State.ItemLimit {
				cmd.Action, cmd.Target = 3, first
			}
		case 'M':
			cmd.Target = first
			if uint32(first) < 5 || first == 255 {
				cmd.Action = 7
			}
		case 'I':
			if uint32(second) <= 42 {
				cmd.Target = second
			}
			if first >= 8 && int(first) <= in.Maximum {
				cmd.Action, cmd.Tech = 9, first
			}
		case 'R':
			if first != -1 {
				cmd.Action, cmd.Target = 3000, first
			}
		case 'H':
			if uint32(first) < 20 {
				cmd.Target = first
				if b.Reachable(int(e.Fields[1]*10+e.Fields[0]), int(first), d.Enemies) {
					cmd.Action = 4
				}
			}
		case 'S', 'W':
			var submit bool
			cmd, submit = b.skillInput(owner, a, text[0], args, count, d, &result)
			if !submit {
				return result
			}
		default:
			return b.simpleInput(e, a, text[0], in, d)
		}
	} else {
		return b.simpleInput(e, a, text[0], in, d)
	}
	stored := b.storeCommand(e, a, cmd, in, d)
	stored.WorkFailure = result.WorkFailure
	return stored
}

func (b *BattleRuntime) simpleInput(e *BattleEntry, a *BattleActor, op byte, in BattleInput, d *resource.Data) BattleSubmission {
	cmd := resource.Command{Target: -1, Tech: -1}
	switch op {
	case 'P':
		if a.Commands[0].Action != 2 {
			cmd.Action = 2
		}
	case 'G':
		cmd.Action = 1
	case 'E':
		cmd.Action = 6
	case 'N':
	default:
		return BattleSubmission{Notify: true}
	}
	return b.storeCommand(e, a, cmd, in, d)
}

func (b *BattleRuntime) storeCommand(e *BattleEntry, a *BattleActor, cmd resource.Command, in BattleInput, d *resource.Data) BattleSubmission {
	result := BattleSubmission{Notify: true}
	l := e.Actor.Player
	mounted := e.Actor.Mount == a
	current := e
	if mounted {
		current = &b.Roster[e.Fields[1]][int(e.Fields[0])%5+5]
	} else if a.Pet != nil {
		current = b.Entry(a.Number)
	}
	if current == nil {
		return BattleSubmission{}
	}
	replaced := false
	if a.Player != nil && (cmd.Action == 4 || cmd.Tech >= 0 && cmd.Action != 9) {
		cmd, replaced = b.replaceSkill(a, cmd, d)
	}
	var tech *resource.Tech
	if !mounted && current.Fields[48] > 0 {
		cmd = resource.Command{Action: 2504, Target: -1, Tech: -1}
	} else if cmd.Action == 9 && a.Player != nil {
		slot := int64(cmd.Tech) + int64(in.Page)*20
		if slot < 8 || slot >= int64(in.Maximum) {
			result.Violation = true
		} else if slot < int64(len(l.Items)) {
			item := l.Items[slot]
			if item != nil && (!battleTarget(cmd.Target, uint32(item.Fields[8])) || item.Fields[3] >= 23 && uint32(item.Category()) >= 8 && item.Fields[7] == 0) {
				result.Violation = true
			}
		}
	} else if cmd.Action != 9 && cmd.Action != 4 && cmd.Action != 1 && cmd.Tech != 7400 && cmd.Tech != 7300 && cmd.Tech >= 0 && d.Skills != nil {
		if idx, ok := d.Skills.TechIndex[cmd.Tech]; ok && idx >= 0 && idx < len(d.Skills.Techs) {
			tech = &d.Skills.Techs[idx]
			result.Violation = !replaced && !battleTarget(cmd.Target, uint32(tech.Fields[5]))
			if a.Player != nil && !replaced {
				if i, ok := d.Skills.SkillIndex[tech.Fields[2]]; ok && i >= 0 && i < len(d.Skills.Skills) {
					result.Violation = result.Violation || !weaponAllowed(PlayerBattleView(l).Weapon, uint32(d.Skills.Skills[i].Fields[7]))
				}
			}
		}
	}
	if result.Violation {
		cmd = resource.Command{Target: -1, Tech: -1}
	}
	index := 0
	if a.Commands[0].Action != -1 {
		index = 1
	}
	a.Commands[index] = cmd
	dual := mounted || a.Player != nil && l.State.DefaultPet == -1
	if index == 1 || !dual {
		a.State = 3
	}
	pass := uint32(a.Commands[0].Action) < 4 && (!dual || uint32(a.Commands[1].Action) < 4)
	if !pass {
		a.ActionFlags |= 0x20000
	} else if current.Fields[66] < 1 && current.Fields[67] < 1 {
		a.PassCount++
	}
	if tech != nil && tech.Fields[8] > 0 {
		a.PassCount = 0
	}
	if a.Player != nil {
		for i := range a.ReservePass {
			if p := l.Pets[i]; p != nil && p.Fields[70]&15 == 1 {
				a.ReservePass[i]++
			}
		}
	} else if a.State == 3 {
		a.CommandCount++
	}
	return result
}
