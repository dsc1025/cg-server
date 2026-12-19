package game

import "github.com/dsc1025/cg-server/internal/resource"

func (w *World) EachBattle(f func(Handle[BattleRuntime], *BattleRuntime) error) error {
	pool := w.battles
	if pool == nil {
		return nil
	}
	for i, slot := range pool.entries {
		if slot.value != nil {
			if err := f(Handle[BattleRuntime]{pool.base + i, slot.generation, pool}, slot.value); err != nil {
				return err
			}
		}
	}
	return nil
}

func (b *BattleRuntime) BeginCommands(now int32) {
	if b.Phase == 1 {
		b.Round, b.Phase, b.lastPoll = 0, 2, 0
	}
	b.commandTime, b.Now = now, now
	for side := range b.Roster {
		for i := 0; i < 10; i++ {
			e := &b.Roster[side][i]
			e.Fields[8] = -1
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			e.Fields[42] = 0
			a.State = 2
			a.ActionFlags &^= 8
			if a.Player != nil {
				a.Player.State.OtherFlags &^= 0x100
			}
			if a.Mount != nil {
				a.State = 9
				a.Mount.State = 2
			}
			for _, c := range []*BattleActor{a, a.Mount} {
				if c == nil {
					continue
				}
				c.Cost = -1
				for j := range c.Commands {
					c.Commands[j] = resource.Command{Action: -1, Target: -1, Tech: -1}
					c.OriginalTech[j] = -1
					c.SelectedSuit[j] = -1
				}
			}
		}
	}
}

func (b *BattleRuntime) AdvanceRound() bool {
	if b.remaining(1) == 0 {
		b.Winner = 0
	}
	if b.remaining(0) == 0 {
		b.Winner = 1
	}
	b.Round++
	if b.Winner == 0 && b.Type != 2 && b.NextWave != -1 {
		if b.NextWave != -2 {
			return true
		}
		b.NextWave = -1
	}
	if b.Winner >= 0 {
		b.Phase = 3
	}
	return false
}
