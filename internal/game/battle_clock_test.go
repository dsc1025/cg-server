package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleCommandClock(t *testing.T) {
	b, _, _ := orderFixture(t, func(lo, hi int) int { return lo })
	b.Phase, b.commandTime = 2, 100
	a := &b.Roster[0][0].Actor
	a.State = 9
	a.Mount = &BattleActor{Number: 3, Owner: 1, Pet: &character.Pet{}, State: 2}
	if p := b.PollCommands(520, true); p.Timeout || p.Execute || len(p.Leave) != 0 {
		t.Fatal(p)
	}
	a.Mount.State = 3
	if b.PollCommands(520, true).Execute || b.PollCommands(519, true).Execute {
		t.Fatal("repeated poll")
	}
	a.Mount.State = 2
	if p := b.PollCommands(521, false); !p.Execute || !p.Timeout || len(p.TimedOut) != 1 || p.TimedOut[0] != 1 {
		t.Fatal(p)
	}
	b.commandTime = 522
	a.Mount = nil
	a.State = 3
	if b.PollCommands(522, false).Execute || !b.PollCommands(523, true).Execute {
		t.Fatal("watcher readiness")
	}
	a.State = 0
	if p := b.PollCommands(524, true); len(p.Leave) != 1 || p.Leave[0] != 1 {
		t.Fatal(p)
	}
	b.Phase = 10
	round := b.Round
	for _, phase := range []int{7, 8, 9} {
		if p := b.PollCommands(600, false); p.Execute || p.Timeout || b.Phase != phase {
			t.Fatal(phase, p)
		}
	}
	if a.State != 2 || b.Round != round+1 || b.commandTime != 600 {
		t.Fatal("spectator clock")
	}
}
