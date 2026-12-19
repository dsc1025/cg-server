package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
	"math"
	"reflect"
	"testing"
)

func TestBattleCaptureRate(t *testing.T) {
	l := &character.Login{}
	l.Status.Modifiers[0] = 2
	r := ReadBattleRules(nil).capture
	v := BattleView{Level: 1, HP: 50, MaxHP: 100}
	if n, ok := r.rate(l, v, 0, 0, 5, 1); !ok || n != 4 {
		t.Fatal(n)
	}
	l.State.JobAncestry = 90
	if n, ok := r.rate(l, v, 0, 0, 5, 1); !ok || n != 13 {
		t.Fatal(n)
	}
	v.MaxHP = 0
	if n, ok := r.rate(l, v, 0, 0, 5, 1); !ok || n != math.MinInt32 {
		t.Fatal(n)
	}
	r = ReadBattleRules(config.Primary{"sealjobs": "-1,80,,91", "sealrarerate": "1,3", "sealjobrate": "7", "sealmaxnormaljobrate": "2"}).capture
	if !reflect.DeepEqual(r.jobs, []int32{80, 91}) || r.rarity != [3]int32{1, 3, 3} || r.divisor != [3]int32{7, 7, 7} || r.limit != 2 {
		t.Fatal(r)
	}
	if !ReadBattleRules(config.Primary{"sealjobs": "2147483648"}).capture.invalid {
		t.Fatal("overflow")
	}
}

func TestBattleCaptureRoll(t *testing.T) {
	q, l := skillAttackFixture(t, 9, "AR:6")
	a, d := &q.Entry(1).Actor, &q.Entry(2).Actor
	d.Spawn = &BattleSpawn{BattleEnemy: &character.BattleEnemy{}}
	d.Enemy.HP, d.Enemy.MaxHP, d.Enemy.Level = 50, 100, 1
	q.data.Enemies = &resource.Enemies{Enemies: []resource.Enemy{{Fields: [46]int32{10: 1}}}, Bases: []resource.EnemyBase{{Fields: [45]int32{10: 2, 32: 1024}}}}
	l.State.Album[31] = math.MinInt32
	l.State.MainJob = 90
	l.Status.Modifiers[0] = 1
	l.Status.LevelLimit = 40
	l.Status.Suits = []int32{7}
	l.Skills = []character.Skill{{ID: 69, Techs: []int32{100, 101}}}
	defs := q.data.Skills
	defs.JobIndex = map[int32]int{90: 0}
	defs.SkillIndex = map[int32]int{69: 0}
	defs.Skills[0].Fields[3] = 6
	defs.Techs[0].Fields[2] = 69
	defs.Techs[1].Fields[2], defs.Techs[1].Fields[3], defs.Techs[1].Text[2] = 69, 6, "AR:100"
	q.data.Crafting.Suits[0].Text[1] = "AR:2"
	card := &character.Item{}
	card.Fields[45], card.Fields[46], card.Fields[47], card.Text[3] = 3, 9, 7, "10"
	r := ReadBattleRules(nil).capture
	var draws [][2]int
	final := 19
	q.roll = func(lo, hi int) int {
		draws = append(draws, [2]int{lo, hi})
		switch hi {
		case 9:
			return 8
		case 100:
			return 80
		}
		return final
	}
	for ; final <= 20; final++ {
		draws = nil
		if success, ok := q.captureRoll(a, d, card, r); !ok || success != (final == 19) || !reflect.DeepEqual(draws, [][2]int{{7, 9}, {0, 100}, {0, 99}}) {
			t.Fatal(final, success, ok, draws)
		}
	}
	draws = nil
	l.Pets = map[int]*character.Pet{0: {}, 1: {}, 2: {}, 3: {}, 4: {}}
	if success, ok := q.captureRoll(a, d, card, r); !ok || success || len(draws) > 0 {
		t.Fatal("full", draws)
	}
	l.Pets = nil
	l.State.Album[31] = 0
	if success, ok := q.captureRoll(a, d, card, r); !ok || success || len(draws) > 0 {
		t.Fatal("album", draws)
	}
}

func TestBattleVictoryRound(t *testing.T) {
	for _, tc := range []struct {
		wave, winner int
		next         bool
	}{{-1, 0, false}, {-2, 0, false}, {3, 0, true}, {3, 1, false}} {
		q, l := skillAttackFixture(t, 6, "")
		q.NextWave = tc.wave
		q.Phase = 2
		round := q.Round
		q.Entry(2).Actor.Flags |= 1
		if tc.winner == 1 {
			q.SideFlags[1] |= 1
			if !q.escape(0, q.data) || l.State.DataFlags1&1 != 0 || q.Entry(1).Actor.State != 6 {
				t.Fatal("escape")
			}
		}
		if q.AdvanceRound() != tc.next || q.Winner != tc.winner || q.Round != round+1 || (q.Phase == 3) == tc.next || tc.wave == -2 && q.NextWave != -1 {
			t.Fatal(tc, q.Winner, q.Phase)
		}
	}
}
