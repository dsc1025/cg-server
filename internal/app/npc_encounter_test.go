package app

import (
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func encounterFixture(t *testing.T, kind int, mode string) (*server, *player, *game.NPC, time.Time) {
	t.Helper()
	s, v, _ := cardFixture(t, "")
	setupBattleWaves(s)
	d := s.cfg.data
	d.Messages = resource.Messages{1: "hello", 2: "again", 3: "missing"}
	d.FindMap(resource.Location{Floor: 1}).EncounterLevel = 4
	fields := []string{mode, "0,2,45,34", "123", "-1", "1", "2", "", "3", "1", "100", "1002", "3", "", "", "", "", "", "", "", "1", "", "", "9"}
	d.NPCs = []resource.NPC{{Type: kind, Name: "门卫", Argument: strings.Join(fields, "|"), Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 18: 11000, 20: 1}}}
	now := time.Unix(1790000000, 0)
	v.login.State.Dir, v.login.State.HP, v.login.State.DefaultPet = 2, 100, -1
	v.login.Status.Values[0] = 100
	v.login.State.DungeonClears = [3]int32{11, 12, 13}
	if s.world.SpawnNPCs(now, false, game.NPCFactory{}) != 1 {
		t.Fatal("spawn")
	}
	for _, h := range s.world.Objects.At(frontCell(s.links[0], v)) {
		if n := s.world.NPC(h); n != nil {
			return s, v, n, now
		}
	}
	t.Fatal("missing npc")
	return nil, nil, nil, now
}

func TestStandEnemyTriggers(t *testing.T) {
	for _, mode := range []string{"1", "2", "3"} {
		for _, talk := range []bool{false, true} {
			s, v, n, now := encounterFixture(t, 9, mode)
			p := s.links[0]
			if talk {
				s.talkNPC(p, v, "", 1, false, now)
				if n.State.Dir != 6 {
					t.Fatal("direction")
				}
			} else {
				v.walk.commands = "c"
				s.advanceWalk(p, v, now)
			}
			want := mode == "3" || mode == "1" && !talk || mode == "2" && talk
			if v.walk.battle != want || (v.login.Items[8] == nil) != want {
				t.Fatal(mode, talk, v.walk.battle, v.login.Items[8] == nil)
			}
			if !want {
				continue
			}
			h := v.battle
			b, _ := s.world.Battle(h)
			if b.AtPosition(10) == nil || b.Completion == nil || !s.initializeBattle(h) {
				t.Fatal("formation")
			}
			b.Now, b.Phase, b.Round, b.Winner = int32(now.Unix()), 3, 1, 0
			for range 2 {
				if !s.world.SettleBattleRewards(h, s.cfg.data, s.cfg.primary) {
					t.Fatal("settle")
				}
			}
			if n.State.BaseImageNumber != 0 || v.login.State.Floor != 2 || v.login.State.DungeonClears != [3]int32{-1, 11, 12} || b.Completion != nil || !s.releaseBattle(h) {
				t.Fatal("win", n.State.BaseImageNumber, cell(p), v.login.State.DungeonClears)
			}
			s.world.TickNPCs(uint32(now.Unix()+59), s.npcChange)
			if n.State.BaseImageNumber != 0 {
				t.Fatal("early")
			}
			s.world.TickNPCs(uint32(now.Unix()+60), s.npcChange)
			if n.State.BaseImageNumber != 11000 || (s.world.Objects.Appearance(n.Object).Event == 2) != (mode != "2") {
				t.Fatal("restore")
			}
		}
	}
}

func TestMineVictoryMarker(t *testing.T) {
	s, v, n, now := encounterFixture(t, 9, "3")
	d := s.cfg.data
	d.Dungeons = resource.NewActiveDungeons(1)
	key := resource.DungeonKey{Config: 4, Sequence: 23}
	if !d.Dungeons.Publish(key, resource.DungeonRows{}) {
		t.Fatal("publish")
	}
	d.Maps[resource.Location{Group: 1, Floor: 77}] = &resource.Map{Width: 4, Height: 4, Sequence: 23, DungeonID: 4}
	d.Items = &resource.Items{Templates: []resource.Template{{Fields: [79]int32{0: 19111, 1: 1, 3: 30, 10: 1, 56: 1}}}, Index: map[int32]int{19111: 0}}
	d.NPCs = append(d.NPCs, resource.NPC{Fields: [22]int32{6: 2, 7: 45, 8: 34, 9: 45, 10: 34, 20: 1}, Argument: "0|1|40|30"})
	if s.world.SpawnNPCs(now, false, game.NPCFactory{}) != 1 {
		t.Fatal("warp")
	}
	p := s.links[0]
	h, ok := s.reserveBattle(p, 1, now)
	if !ok || s.joinBattle(h, p, 0) != 0 {
		t.Fatal("battle")
	}
	b, _ := s.world.Battle(h)
	b.Now = int32(now.Unix())
	e := npcEncounter{mine: true, markFloor: 77, destination: game.Cell{Floor: 2, X: 45, Y: 34}}
	s.npcVictory(h, n.Object, v.login.State.Name, e, 23)
	if v.login.State.DungeonClears[0] != 23 || cell(p) != e.destination {
		t.Fatal("destination")
	}
	for _, h := range s.world.Objects.At(e.destination) {
		if warp := s.world.NPC(h); warp != nil && warp.State.WhichType == 7 {
			t.Fatal("warp still exists")
		}
	}
	at := game.Cell{Map: 1, Floor: 77, X: 1, Y: 1}
	objects := s.world.Objects.At(at)
	if len(objects) != 1 || d.Dungeons.FinishMine(23) {
		t.Fatal("marker", objects)
	}
	item := s.world.Objects.Appearance(objects[0]).Item
	if item == nil || item.Fields[0] != 19111 || item.Text[2] != v.login.State.Name {
		t.Fatal("owner")
	}
	if !d.Dungeons.Release(key) || !d.Dungeons.Publish(key, resource.DungeonRows{}) || !d.Dungeons.FinishMine(23) {
		t.Fatal("reused sequence")
	}
}

func TestNPCEncounterParty(t *testing.T) {
	s, v, n, now := encounterFixture(t, 8, "2")
	p, q := s.links[0], s.links[1]
	u := s.observer(q)
	v.walk.members[0], u.walk.follower = q.entry.ID, true
	u.login.State.HP, u.login.State.Level, u.login.State.ItemLimit = 100, 10, 28
	u.login.Status.Values[0] = 100
	run := func(text string) bool {
		r := eventRun{server: s, p: p, v: v, n: n, now: now}
		return r.action("encount" + text)
	}
	arg := n.Definition.Argument
	if run(arg) || v.login.Items[8] == nil || v.walk.battle {
		t.Fatal("missing item")
	}
	if !s.world.EditAssets(u.presence, &u.login, func(l *character.Login) bool {
		l.Items = make([]*character.Item, 28)
		l.Items[9] = &character.Item{Fields: [79]int32{0: 123}}
		return true
	}) {
		t.Fatal("items")
	}
	if run(strings.Replace(arg, "|100|", "|999|", 1)) || v.login.Items[8] == nil || u.login.Items[9] == nil || v.walk.battle {
		t.Fatal("bad wave")
	}
	if !run(arg) || v.login.Items[8] != nil || u.login.Items[9] != nil || v.battle != u.battle {
		t.Fatal("start")
	}
	h := v.battle
	b, _ := s.world.Battle(h)
	if !s.initializeBattle(h) || !s.leaveCombat(q.entry.ID, u, true) {
		t.Fatal("logout")
	}
	b.Phase, b.Winner, b.Round = 3, 1, 1
	if err := s.pollBattle(h, b, now); err != nil || v.walk.battle || n.State.BaseImageNumber == 0 || cell(p).Floor != 1 || cell(q).Floor != 1 || v.login.State.DungeonClears[0] != 11 {
		t.Fatal("loss", err)
	}
}
