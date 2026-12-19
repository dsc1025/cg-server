package game

import "fmt"

func (b *BattleRuntime) LevelAverages(ignoreOne bool) {
	for side := range b.Roster {
		var sum, count, ones int32
		for slot := 0; slot < 10; slot++ {
			a := &b.Roster[side][slot].Actor
			if a.Number < 0 {
				continue
			}
			v, flags := a.view(nil)
			if flags&1 != 0 || v.HP <= 0 {
				continue
			}
			sum += v.Level
			count++
			if v.Level == 1 {
				ones++
			}
		}
		if side == 1 && ignoreOne && count != ones && (count-ones)*16 < sum-ones {
			sum -= ones
			count -= ones
		}
		b.Counters[side] = sum / max(1, count)
	}
}

func (b *BattleRuntime) clearWave() bool {
	if !b.Output.Append("CLR|") {
		return false
	}
	for i := 0; i < 10; i++ {
		e := &b.Roster[1][i]
		a := &e.Actor
		if a.Number < 0 || a.State == 6 {
			continue
		}
		if a.ActionFlags&1 == 0 && !b.Output.Append(fmt.Sprintf("%X|", uint32(e.Fields[0]+10))) {
			return false
		}
		a.State = 6
	}
	return b.Output.Append("FF|")
}
