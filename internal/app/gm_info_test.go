package app

import (
	"bufio"
	"fmt"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMInfoPackets(t *testing.T) {
	s, clients := visibilityServer(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Debugger = 1
	v.login.State.Fame = 25
	s.cfg.messages = map[int32]string{582: "missing", 2001: "guild %d %d %d %d %d %d %d"}
	s.observer(s.links[1]).login.State.Level = 33
	clients[0].SetReadDeadline(time.Now().Add(3 * time.Second))
	reader := bufio.NewReader(clients[0])
	read := func(cmd string) []string {
		t.Helper()
		out, ok := s.gmCommand(p, v, request{}, cmd)
		if !ok || out != "" {
			t.Fatal(cmd, out)
		}
		s.sendSelection(p, []byte("end\n"))
		var rows []string
		for {
			line, err := reader.ReadString('\n')
			if err != nil {
				t.Fatal(err)
			}
			if line == "end\n" {
				return rows
			}
			rows = append(rows, line)
		}
	}
	rows := read("info 1suffix")
	if len(rows) != 13 || rows[0] != gmChat("name:b i:1 B:0 BB:0 LV:33 EXP:0", 4) || !strings.HasPrefix(rows[9], strings.TrimSuffix(gmChat("Fame: [25]", 0), " 0 0 \n")) || rows[12] != gmChat("guild 0 0 0 0 0 0 0", 0) {
		t.Fatal(rows)
	}
	if out, _ := s.gmCommand(p, v, request{}, "info -1"); out != textPacket("Zd", "missing") {
		t.Fatal(out)
	}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{0: {Fields: [73]int32{0: 3}, Text: [5]string{"龙"}}}
		l.State.PetSequences[0] = 77
		return true
	}) {
		t.Fatal("pet")
	}
	rows = read("info")
	if len(rows) != 13 || rows[10] != gmChat("Pet: [龙] [] [] [] []", 0) {
		t.Fatal(rows)
	}
	n := v.presence.Pets[0].Number()
	rows = read(fmt.Sprintf("info %d", n))
	if len(rows) != 9 || rows[0] != gmChat(fmt.Sprintf("name:龙 i:%d B:0 BB:0 LV:0 EXP:0 MakeSeq:77", n), 4) {
		t.Fatal(rows)
	}
	s.cfg.data.NPCs = []resource.NPC{{Type: 8, Name: "店", Fields: [22]int32{6: 1, 7: 4, 8: 3, 9: 4, 10: 3, 20: 1}}}
	if s.world.SpawnNPCs(time.Unix(10, 0), false, game.NPCFactory{}) != 1 {
		t.Fatal("npc")
	}
	obj, _ := s.world.Objects.Get(s.world.Objects.At(game.Cell{Floor: 1, X: 4, Y: 3})[0])
	rows = read(fmt.Sprintf("info %d", obj.Fields[1]))
	if len(rows) != 9 || !strings.Contains(rows[0], "店") {
		t.Fatal(rows)
	}
}

func TestGMInfoEnemy(t *testing.T) {
	s, v, send := gmFixture(t)
	setupBattleWaves(s)
	v.trial = 8
	send("[battlein]")
	b, ok := s.world.Battle(v.battle)
	if !ok {
		t.Fatal("battle")
	}
	actor := &b.AtPosition(10).Actor
	c := gmCall{s: s, v: v}
	view, _, reason := c.infoTarget(actor.Number)
	if reason != "" || view.fields[0] != 2 || view.fields[9] != actor.Enemy.HP || view.fields[8] != 4 {
		t.Fatal(reason, view)
	}
}
