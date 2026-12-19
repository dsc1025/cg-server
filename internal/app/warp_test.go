package app

import (
	"bufio"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"strings"
	"testing"
	"time"
)

func TestFollowerWarpItem(t *testing.T) {
	s, clients := visibilityServer(t)
	m := s.cfg.data.FindMap(resource.Location{Floor: 2})
	m.Extension = []byte{1}
	m.Tiles, m.Collision, m.Objects = make([]uint16, 10000), make([]uint16, 10000), make([]uint16, 10000)
	s.cfg.data.Crafting = &resource.Crafting{}
	s.cfg.data.Skills = &resource.Skills{}
	p, q := s.links[0], s.links[3]
	leader, user := s.observer(p), s.observer(q)
	leader.walk.members[0], user.walk.follower = q.entry.ID, true
	item := &character.Item{Fields: [79]int32{3: 30, 6: 1, 9: 2, 10: 2, 63: 1}, Text: [13]string{7: "IuWr"}}
	if !s.world.EditAssets(user.presence, &user.login, func(l *character.Login) bool {
		l.State.ItemLimit = 28
		l.Items = make([]*character.Item, 28)
		l.Items[8] = item
		return true
	}) || !q.batch.Motion("pending") {
		t.Fatal("follower setup")
	}
	use := func(arg string) string {
		t.Helper()
		item.Text[3] = arg
		status, reply := s.receiveItem(request{entry: q.entry, now: time.Unix(100, 0),
			fields: []string{"Ak", protocol.Number(29), protocol.Number(30), protocol.Number(8), protocol.Number(0)}})
		if status != handled {
			t.Fatal(status)
		}
		return string(reply)
	}
	before, other := cell(p), cell(q)
	if use("0|99|45|34") != "" || cell(p) != before || cell(q) != other || item.Fields[9] != 2 {
		t.Fatal("invalid map")
	}
	leader.displaySlot = 0
	if use("0|2|45|34") != "" || cell(p) != before || cell(q) != other || item.Fields[9] != 2 {
		t.Fatal("invalid leader display")
	}
	leader.displaySlot = -1
	to := game.Cell{Floor: 2, X: 45, Y: 34}
	if !strings.HasPrefix(use("0|2|45|34"), "rU ") || cell(p) != to || cell(q) != to ||
		user.login.Items[8] != item || item.Fields[9] != 1 || len(leader.presence.Items) != 0 {
		t.Fatal("follower payment")
	}
	for _, index := range []int{0, 3} {
		reader := bufio.NewReader(clients[index])
		var packet string
		for {
			line, err := reader.ReadString('\n')
			if err != nil {
				t.Fatal(index, err)
			}
			packet += line
			if strings.HasPrefix(line, "zzd ") {
				break
			}
		}
		if strings.Count(packet, leader.parameterPacket(51, 0)) != 1 || strings.Count(packet, user.parameterPacket(51, 0)) != 1 ||
			strings.Count(packet, leader.parameterPacket(41, 1)) != 1 || strings.Contains(packet, user.parameterPacket(41, 1)) {
			t.Fatal("arrival events", index)
		}
		if index == 3 && !strings.Contains(packet, textPacket("NI", "pending")+"GmNM ") {
			t.Fatal("pending movement")
		}
	}
	q.batch.Flush(func([]byte) bool {
		t.Fatal("movement sent twice")
		return false
	})
}

func TestWarpParty(t *testing.T) {
	s := walkServer(t)
	p, q := s.links[0], s.links[3]
	v, w := s.observer(p), s.observer(q)
	old := cell(p)
	dest := game.Cell{Floor: 2, X: 45, Y: 34}
	for i := 0; i < 5; i++ {
		if _, ok := s.world.Objects.Add(game.Object{Fields: [12]int32{2, 1, 0, 1, 1, 1}}); !ok {
			t.Fatal("fill")
		}
	}
	v.walk.members[0] = q.entry.ID
	w.walk.follower = true
	w.walk.commands = "aaa"
	if s.warpParty(p, resource.Point{X: -1}, time.Now()) {
		t.Fatal("invalid")
	}
	w.login.State.WhichType = 0
	if s.warpParty(p, point(dest), time.Now()) || cell(p) != old {
		t.Fatal("invalid follower")
	}
	w.login.State.WhichType = 1
	w.displaySlot = 0
	if s.warpParty(p, point(dest), time.Now()) || cell(p) != old || s.observer(p) != v || len(s.world.Objects.At(dest)) != 0 {
		t.Fatal("rollback")
	}
	w.displaySlot = -1
	s.cfg.data.Warps = map[resource.Point]resource.Point{point(old): point(dest)}
	for _, project := range []bool{false, true} {
		r, err := s.readRegion([6]int32{old.Map, old.Floor, old.X, old.Y, old.X + 1, old.Y + 1}, project)
		if err != nil || len(r.layers[2]) != 1 || r.layers[2][0] != 10 {
			t.Fatal(project, r.layers[2], err)
		}
	}
	_, out := s.receiveWarp(request{entry: p.entry, fields: []string{"pg", protocol.Number(10), "1", protocol.Number(40), protocol.Number(30), "8"}})
	if string(out) != Numbers("EZ", 1, 1) || cell(p) != dest || cell(q) != dest || s.observer(p) != v || s.observer(q) != w || w.walk.commands != "" || w.walk.sequence != 257 || len(s.world.Objects.At(old)) != 0 || len(s.world.Objects.At(dest)) != 2 {
		t.Fatal(string(out), cell(p), cell(q))
	}
}
