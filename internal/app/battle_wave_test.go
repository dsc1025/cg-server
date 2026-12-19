package app

import (
	"io"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleWaveDelivery(t *testing.T) {
	s, clients := visibilityServerWithBattles(t, 2)
	read := func(i int, want string) {
		t.Helper()
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(clients[i], buf); err != nil || string(buf) != want {
			t.Fatal(i, string(buf), want, err)
		}
	}
	setupBattleWaves(s)
	checkBattleWaves(t, s, read)
}

func setupBattleWaves(s *server) {
	d := s.cfg.data
	s.cfg.primary = config.Primary{"petdropbpmax": "0"}
	s.itemRoll = func(lo, hi int) int { return lo }
	s.petFactory = character.PetFactory{Data: d, Config: s.cfg.primary, Identity: character.NewGenerator(11), Roll: s.itemRoll}
	var group resource.EnemyGroup
	for i := range group.Enemies {
		group.Enemies[i] = -1
	}
	group.Enemies[0] = 0
	group.Names[1] = "0,1,2,3,4,5,6,7,8,9"
	group.Fields[0], group.Fields[1], group.Fields[2], group.Fields[13] = 42, -1, -1, 1
	d.Enemies = &resource.Enemies{Groups: []resource.EnemyGroup{group}, Enemies: make([]resource.Enemy, 1), Bases: make([]resource.EnemyBase, 1)}
	d.Enemies.Enemies[0].Fields = [46]int32{2: 4, 3: 4, 5: 1, 8: 10}
	d.Enemies.Bases[0].Fields[29] = 0x18e16
	d.Encounters = []resource.Encounter{{0: 100, 3: 1, 6: 99, 7: 99, 10: 1, 12: 101, 13: 100, 14: 42, 24: 1}, {0: 101, 10: 1, 12: -1, 14: 42, 24: 1}}
}

func checkBattleWaves(t *testing.T, s *server, read func(int, string)) {
	p, q, r := s.links[0], s.links[1], s.links[2]
	v, u := s.observer(p), s.observer(q)
	v.walk.members[0], u.walk.follower = q.entry.ID, true
	v.trial, u.trial = 8, 1
	now := time.Unix(1790000000, 0)
	h, code := s.createEncounter(p, game.EncounterRequest{}, now)
	b, ok := s.world.Battle(h)
	if code != 0 || !ok || b.Resource != 22970 || b.Presentation != 22977 || b.Category != 6 || b.SkillFlags&4 == 0 || b.AtPosition(10) == nil {
		t.Fatal("encounter", code)
	}
	read(0, "dAgg 7 5YB \n")
	read(1, "dAgg 6 5Lb \n")
	if s.nextBattleWave(h, now) != 1 || b.AtPosition(11) == nil || b.NextWave != -1 || b.Resource != 22970 {
		t.Fatal("wave")
	}
	if !s.releaseBattle(h) || s.nextBattleWave(h, now) != -1 {
		t.Fatal("stale")
	}
	v.area.Override8A4, v.area.Override89C = 1, 100
	v.login.State.Level, u.login.State.Level = 20, 20
	if _, code = s.createEncounter(p, game.EncounterRequest{}, now); code != 11 || v.walk.battle || u.walk.battle {
		t.Fatal("avoid", code)
	}
	read(0, "dAgg 0 5YB \n")
	h, code = s.prepareDuel(p, r, now)
	if code != 0 || !s.sendBattleModes(h) {
		t.Fatal("duel", code)
	}
	before := Numbers("MTg", 10800, 0) + maskedNumbers("aPc", 16, 0)
	read(0, before+"dAgg 2 5YD \n")
	read(1, before+"dAgg 2 5KX \n")
	read(2, before+"dAgg 2 5KX \n")
	watch, ok := s.watchBattle(s.links[3], h, now)
	if !ok || !s.sendBattleModes(watch) {
		t.Fatal("watch")
	}
	read(3, "dAgg 3 5KX \n")
	if !s.releaseBattle(watch) || !s.releaseBattle(h) {
		t.Fatal("release")
	}
}
