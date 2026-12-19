package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestGMResetNPC(t *testing.T) {
	s, v, send := gmFixture(t)
	v.login.State.Dir = 2
	at := frontCell(s.links[0], v)
	d := s.cfg.data
	for i, name := range []string{"门", "商人"} {
		x := at.X + int32(i)
		d.NPCs = append(d.NPCs, resource.NPC{Type: 8 * i, Name: name, Argument: "0|1|4|4", Fields: [22]int32{6: 1, 7: x, 8: at.Y, 9: x, 10: at.Y, 20: 1}})
	}
	if s.world.SpawnNPCs(time.Unix(10, 0), false, game.NPCFactory{}) != 2 {
		t.Fatal("spawn")
	}
	objects := s.world.Objects.At(at)
	var h game.Handle[game.Object]
	for _, id := range objects {
		if s.world.NPC(id) != nil {
			h = id
			break
		}
	}
	if s.world.NPC(h) == nil {
		t.Fatal("missing NPC")
	}
	v.dialogue.object = h
	defs := d.NPCs
	d.NPCs = nil
	if got := send("[resetnpc]"); got != textPacket("Zd", "GM command failed: NPC definitions unavailable.") || s.world.NPC(h) == nil {
		t.Fatal(got)
	}
	d.NPCs = defs
	if got := send("[resetnpc]"); got != textPacket("Zd", "reset Npc (门)") || s.world.NPC(h) != nil || v.dialogue.object == h {
		t.Fatal(got)
	}
	if got := send("[resetnpc]"); got != textPacket("Zd", "GM command failed: reset Npc not found.") {
		t.Fatal(got)
	}
	if s.world.SpawnNPCs(time.Unix(11, 0), false, game.NPCFactory{}) != 1 || s.world.NPC(h) != nil || len(s.world.Objects.At(at)) != len(objects) {
		t.Fatal("respawn")
	}
}
