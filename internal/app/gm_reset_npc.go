package app

import (
	"fmt"

	"github.com/dsc1025/cg-server/internal/game"
)

func (c *gmCall) resetNPC() string {
	s := c.s
	at := frontCell(c.p, c.v)
	if s.world == nil || s.world.Objects == nil || at.X < 0 || at.Y < 0 {
		return c.fail("NPC map unavailable")
	}
	for _, h := range s.world.Objects.At(at) {
		n := s.world.NPC(h)
		if n == nil || n.State.WhichType <= 3 {
			continue
		}
		if s.cfg.data == nil || s.cfg.data.NPCs == nil {
			return c.fail("NPC definitions unavailable")
		}
		if !s.world.HasNPCDefinition(n) {
			return c.fail("NPC definition unavailable")
		}
		c.target += fmt.Sprintf(" npc_object=%d", h.Number())
		reply := "reset Npc (" + prepared(n.State.Name, 32) + ")"
		refresh := s.world.Objects.Appearance(h).Event != 0 || n.State.WhichType != 40 && n.State.HP != 0
		if !s.world.ReleaseNPC(h) {
			return c.fail("NPC release failed")
		}
		s.npcChange(game.NPCChange{Object: h, Cell: at, Remove: true, Region: refresh})
		return textPacket("Zd", reply)
	}
	return c.fail("reset Npc not found")
}
