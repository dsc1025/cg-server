package game

type BattlePoll struct {
	Execute, Timeout bool
	Leave, TimedOut  []int
}

func (b *BattleRuntime) CommandsDue(now int32) bool {
	return b.Phase == 2 && now > b.lastPoll
}

func (b *BattleRuntime) PollCommands(now int32, watchersReady bool) BattlePoll {
	var poll BattlePoll
	switch b.Phase {
	case 7:
		b.commandTime = now
		for i := 0; i < 10; i++ {
			a := &b.Roster[0][i].Actor
			if a.Number >= 0 && a.State != 8 {
				a.State = 2
			}
		}
		b.Phase = 8
		return poll
	case 8:
		b.Round++
		b.Phase = 9
	case 10:
		b.Phase = 7
		return poll
	case 2:
		if now <= b.lastPoll {
			return poll
		}
		b.lastPoll = now
	default:
		return poll
	}
	poll.Timeout = b.commandTime+420 < now
	ready := watchersReady
	for side := range b.Roster {
		for i := 0; i < 10; i++ {
			a := &b.Roster[side][i].Actor
			if a.Number < 0 {
				continue
			}
			number := a.Number
			if a.Mount != nil {
				a = a.Mount
			}
			if b.Phase == 2 && b.SideKind[side] != 1 {
				switch a.State {
				case 1, 3, 5, 8:
				case 2:
					ready = false
				default:
					poll.Leave = append(poll.Leave, number)
				}
			}
			if poll.Timeout && a.State == 2 && a.Enemy.Kind != 2 {
				if a.Pet != nil {
					number = a.Owner
				}
				duplicate := false
				for _, n := range poll.TimedOut {
					if n == number {
						duplicate = true
						break
					}
				}
				if !duplicate {
					poll.TimedOut = append(poll.TimedOut, number)
				}
			}
		}
	}
	poll.Execute = b.Phase == 2 && (ready || poll.Timeout)
	return poll
}
