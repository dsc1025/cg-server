package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestGMRooms(t *testing.T) {
	s, v, send := gmFixture(t)
	d := s.cfg.data
	a := &v.login.State
	a.HouseID, a.HouseLimit = 0, 0
	d.Rooms = [][18]int32{{0: 1, 7: 11, 8: 12, 15: 30, 16: 31, 17: -1}, {0: 7, 1: 1, 7: 15, 8: 16, 15: 40, 16: 40, 17: -1}}
	for _, r := range d.Rooms {
		floor := r[16]
		d.Maps[resource.Location{Group: 3, Floor: uint32(floor)}] = &resource.Map{HouseRoom: r[0], Width: 32, Height: 32, Extension: []byte{1}, Collision: make([]uint16, 1024), Tiles: make([]uint16, 1024), Objects: make([]uint16, 1024)}
	}
	s.cfg.messages[1395] = "%s home"
	s.cfg.messages[1397] = "%s hall"
	check := func(cmd, want string) {
		t.Helper()
		if got := send("[" + cmd + "]"); got != want {
			t.Fatalf("%s got %q want %q", cmd, got, want)
		}
	}
	none := gmChat("You don't have room.", 0)
	check("checkroomlimit", none)
	check("roomset bad", gmChat("roomset err", 0))
	check("roomset 1 3600", gmChat("roomset 1 OK", 0)+gmChat("    Rest 0:60:00", 0))
	check("checkroomlimit", gmChat("    Rest 0:60:00", 0))
	if a.HouseLimit != 3700 || d.Maps[resource.Location{Group: 3, Floor: 31}].Name != a.Name+" home" {
		t.Fatal(a.HouseLimit)
	}
	check("roomset 9 1", gmChat("roomset err", 0)+gmChat("    Rest 0:60:00", 0))
	if a.HouseID != 1 {
		t.Fatal("invalid room")
	}
	v.login.House = map[int]*character.Item{0: {Fields: [79]int32{75: 2, 76: 3}}}
	check("roomset 7 60", gmChat("roomset 7 OK", 0)+gmChat("    Rest 0:00:60", 0))
	if v.login.House[0].Fields[75] != 15 || v.login.House[0].Fields[76] != 16 {
		t.Fatal("migration")
	}
	check("roomset 7 0", gmChat("roomset 7 OK", 0)+gmChat("    Rest 0:00:00", 0))
	check("checkroomlimit", none)
	d.Rooms[1][17] = 2
	check("roomwarp", textPacket("Zd", "Warped 1 party members."))
	if a.MapID != 3 || a.Floor != 31 || a.X != 15 || a.Y != 16 {
		t.Fatal("fallback", a.Floor, a.X, a.Y)
	}
	d.Rooms[1][17] = -1
	peer := s.observer(s.links[1])
	v.walk.members[0] = s.links[1].entry.ID
	peer.walk.follower = true
	peer.walk.battle = true
	check("roomwarp", textPacket("Zd", "GM command failed: party member state prevents warp."))
	if a.Floor != 31 {
		t.Fatal("premature transfer")
	}
	peer.walk.battle = false
	check("roomwarp", textPacket("Zd", "Warped 2 party members."))
	if a.Floor != 40 || peer.login.State.Floor != 40 {
		t.Fatal("party")
	}
}
