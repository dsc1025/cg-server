package game

import (
	"strings"
	"testing"
)

func TestBattleWaveEnd(t *testing.T) {
	q, _ := skillAttackFixture(t, 1, "")
	q.NextWave = 1
	q.Entry(2).Actor.Flags = 1
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if !strings.HasSuffix(string(q.Transcript), "CLR|A|FF|") || q.Entry(2).Actor.State != 6 || !q.AdvanceRound() {
		t.Fatal(string(q.Transcript), q.Winner)
	}
}

func TestBattleWaveAverages(t *testing.T) {
	q, _ := targetFixture(t, 1, 2)
	q.Entry(1).Actor.Player.State.Level = 6
	q.Entry(2).Actor.Enemy.Level = 1
	q.Entry(11).Actor.Enemy.Level = 16
	q.Entry(12).Actor.Enemy.Level = 60
	q.Entry(12).Actor.Flags = 1
	q.LevelAverages(true)
	if q.Counters != [2]int32{6, 8} {
		t.Fatal(q.Counters)
	}
	q.Entry(11).Actor.Enemy.Level = 17
	q.LevelAverages(true)
	if q.Counters[1] != 17 {
		t.Fatal(q.Counters)
	}
	q.LevelAverages(false)
	if q.Counters[1] != 9 {
		t.Fatal(q.Counters)
	}
}
