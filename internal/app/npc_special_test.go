package app

import (
	"bufio"
	"strings"
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestNPCBossBox(t *testing.T) {
	if f := bossBoxFields(&resource.NPC{Argument: "999999999999,3,0,2|1,7,45,34|9"}); f != [6]int32{30, 9, 0, 2, 45, 34} {
		t.Fatal(f)
	}
	s, clients := visibilityServer(t)
	d := s.cfg.data
	m := d.Maps[resource.Location{Floor: 1}]
	m.Extension = []byte{1}
	m.Tiles, m.Objects, m.Collision = make([]uint16, 10000), make([]uint16, 10000), make([]uint16, 10000)
	d.NPCs = []resource.NPC{{Type: 10, Argument: "0|0,2,45,34|9", Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 20: 1}}}
	d.Items = &resource.Items{}
	s.cfg.messages = map[int32]string{839: "gold %d"}
	s.itemRoll = func(lo, hi int) int { return lo }
	if s.world.SpawnNPCs(time.Unix(50, 0), false, game.NPCFactory{}) != 1 {
		t.Fatal("spawn")
	}
	p, q := s.links[0], s.links[1]
	v, u := s.observer(p), s.observer(q)
	v.walk.members[0], u.walk.follower = q.entry.ID, true
	v.login.State.Dir = 2
	s.pickup(p, v, 2, time.Unix(51, 0))
	for i, peer := range []*link{p, q} {
		if cell(peer) != (game.Cell{Floor: 2, X: 45, Y: 34}) || s.observer(peer).login.State.Gold != 1 {
			t.Fatal(i, cell(peer), s.observer(peer).login.State.Gold)
		}
		s.sendSelection(peer, []byte("end\n"))
		r := bufio.NewReader(clients[i])
		var out strings.Builder
		for {
			line, err := r.ReadString('\n')
			if err != nil {
				t.Fatal(err)
			}
			if line == "end\n" {
				break
			}
			out.WriteString(line)
		}
		packet := out.String()
		if strings.Count(packet, "wiB 9 ") != 1 || strings.Index(packet, "Zd gold\\S1 ") < 0 || strings.Index(packet, "wiB 9 ") > strings.Index(packet, "OaHi ") || !strings.Contains(packet, "TNT ") {
			t.Fatal(packet)
		}
	}
	if !u.walk.follower || len(s.world.Objects.At(game.Cell{Floor: 1, X: 41, Y: 30})) == 0 {
		t.Fatal("party or box lost")
	}
}

func TestNPCMineDialogue(t *testing.T) {
	s := walkServer(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Dir = 2
	s.cfg.messages = map[int32]string{847: "%s|%s|%s", 851: "银"}
	s.cfg.data.NPCs = []resource.NPC{{Type: 13, Argument: "|||1", Fields: [22]int32{6: 1, 7: 41, 8: 30, 9: 41, 10: 30, 20: 1}}}
	now := time.Unix(50, 0)
	if s.world.SpawnNPCs(now, false, game.NPCFactory{}) != 1 {
		t.Fatal("spawn")
	}
	for _, h := range s.world.Objects.At(frontCell(p, v)) {
		if n := s.world.NPC(h); n != nil {
			n.Mine.Owner, n.Mine.Name = "甲", "甲矿"
		}
	}
	if got := s.talkNPC(p, v, "", 2, false, now); !strings.HasSuffix(got, "甲矿|银|甲 \n") {
		t.Fatal(got)
	}
	v.walk.battle = true
	if got := s.talkNPC(p, v, "", 2, false, now); got != "" {
		t.Fatal(got)
	}
}
