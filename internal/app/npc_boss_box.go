package app

import (
	"fmt"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
)

func bossBoxFields(n *resource.NPC) [6]int32 {
	var f [6]int32
	n.ArgumentGroup(1, f[2:])
	n.ArgumentGroup(0, f[:4])
	n.ArgumentGroup(2, f[1:2])
	f[0] = max(1, min(30, f[0]))
	return f
}

func (s *server) pickBossBox(p *link, v *player, n *game.NPC, now int32) {
	if n.Definition == nil || s.itemRoll == nil || s.cfg.data.Items == nil {
		return
	}
	f := bossBoxFields(n.Definition)
	to := point(game.Cell{Map: f[2], Floor: f[3], X: f[4], Y: f[5]})
	ids := s.partyIDs(p, v)
	peers := make([]*link, 0, len(ids))
	for _, id := range ids {
		q := s.links[id.Slot]
		if s.observer(q) == nil || q.entry.ID != id {
			return
		}
		peers = append(peers, q)
	}
	candidates := s.boxCandidates(18002, len(peers), int(f[0]))
	for _, q := range peers {
		u := s.observer(q)
		available := s.world.FreeItemSlots()
		var packet string
		if !s.world.EditAssets(u.presence, &u.login, func(*character.Login) bool {
			packet = s.awardBox(u, now, f[0], candidates, &available)
			return true
		}) {
			return
		}
		s.sendSelection(q, []byte(packet))
	}
	for _, q := range peers {
		if f[1] > 0 {
			s.sendSelection(q, []byte(Numbers("wiB", f[1])))
		}
		s.transferPlayers(q, to, time.Unix(int64(now), 0), false, nil)
	}
	if len(peers) > 1 {
		if leader := s.observer(peers[0]); leader != nil {
			a, r := &leader.login.State, &leader.login.Status
			packet := []byte(textPacket("TNT", fmt.Sprintf("%s|%d|%d|%d|%d|", protocol.Number(int32(leader.presence.Object.Number())), a.HP, r.Values[0], a.ForcePoint, r.Values[1])))
			for _, q := range peers {
				s.sendSelection(q, packet)
			}
		}
	}
}
