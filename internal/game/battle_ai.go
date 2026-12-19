package game

import "github.com/dsc1025/cg-server/internal/resource"

func (b *BattleRuntime) chooseEnemy(e *BattleEntry, pos int, d *resource.Data, cmd *resource.Command) (int, int32) {
	a := &e.Actor
	b.Markers[1] = 0
	if pos == 50 {
		b.Markers[1] = 1
	}
	ai, ok := d.Enemies.AI[a.AI]
	if !ok {
		return -1, cmd.Target
	}
	snapshot, ok := b.Snapshot(int(b.Markers[1]), d.Enemies)
	if !ok {
		return -2, cmd.Target
	}
	v := a.Enemy
	self := resource.AISelf{HP: v.HP, MaxHP: v.MaxHP, FP: v.FP, MaxFP: v.MaxFP}
	selected := ai.Choose(self, &snapshot, int32(pos), int(e.Fields[70]), d.Skills, b.roll, cmd)
	if selected < -1 {
		return -2, cmd.Target
	}
	if a.PreviousRule == -1 && selected >= 0 {
		a.PreviousRule = selected
	}
	raw := cmd.Target
	if e.Fields[66] > 0 || e.Fields[67] > 0 {
		cmd.Action = 0
	}
	if selected >= 0 {
		cmd.Target = cmd.BattleTarget(d.Skills)
	}
	return selected, raw
}

func (b *BattleRuntime) EnemyCommands(position int, d *resource.Data) bool {
	if b.roll == nil || d == nil || d.Enemies == nil || d.Skills == nil {
		return false
	}
	if b.SideKind[1] != 1 {
		return true
	}
	var raw resource.Command
	selected := 0
	for slot := 0; slot < 10; slot++ {
		e := &b.Roster[1][slot]
		a := &e.Actor
		if a.Number < 0 || a.Enemy.Kind != 2 {
			continue
		}
		a.PreviousRule = -1
		pos := 10 + int(e.Fields[0])
		if position > 0 && position != pos {
			continue
		}
		if b.SideFlags[1]&1 != 0 {
			a.Commands[0].Action, a.Commands[0].Tech, a.State = 0, -1, 3
			continue
		}
		cmd := raw
		if _, ok := d.Enemies.AI[a.AI]; ok {
			selected, raw.Target = b.chooseEnemy(e, pos, d, &cmd)
			if selected < -1 {
				return false
			}
			raw.Action, raw.Tech = cmd.Action, cmd.Tech
		} else if selected >= 0 {
			cmd.Target = cmd.BattleTarget(d.Skills)
		}
		a.State = 3
		if selected == -1 {
			a.Commands[0] = resource.Command{Target: -1, Tech: -1}
			continue
		}
		a.Commands[0] = cmd
		if position == 1 || !a.TwoActions {
			continue
		}
		cmd.Target = raw.Target
		selected, raw.Target = b.chooseEnemy(e, pos, d, &cmd)
		if selected < -1 {
			return false
		}
		raw.Action, raw.Tech = cmd.Action, cmd.Tech
		if selected >= 0 {
			a.Commands[1] = cmd
		}
	}
	return true
}
