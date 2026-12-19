package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/storage"
	"testing"
)

func TestGMGuardian(t *testing.T) {
	s, v, send := gmFixture(t)
	v.login.State.GuildID = 7
	g := &storage.Guild{ID: 7}
	g.RoomType = 1
	s.guilds = storage.GuildRegistry{7: g}
	done := textPacket("Zd", "GM command completed.")
	for _, test := range [][2]string{
		{"[setisuse 1 1]", done}, {"[setmonsname 1 火兽]", done}, {"[checkmonsname]", gmChat("monsterName = 火兽", 4)}, {"[checkisuse]", gmChat("isUse = 1", 4)}, {"[checkroomid]", gmChat("roomID = 2", 4)}, {"[setisuse 3 1]", textPacket("Zd", gmUnknown)},
	} {
		if got := send(test[0]); got != test[1] {
			t.Fatal(test, got)
		}
	}
	slots := s.world.GuildGuardians[7]
	if !slots[1].Active || slots[1].Name != "火兽" || send("[setisuse 1 0]") != done || slots[1].Active {
		t.Fatal(slots)
	}
	s.cfg.data = &resource.Data{Items: &resource.Items{Index: map[int32]int{7: 0}, Templates: []resource.Template{{Text: [13]string{"果"}}}}}
	s.cfg.messages[1854] = "空"
	s.cfg.data.Guild.Favorites = [][4]int32{{7, 1, 25, -1}}
	if got := send("[checkfavor]"); got != textPacket("Zd", "(7) 果(+1) -> 25%(-1) 空") {
		t.Fatal(got)
	}
}
