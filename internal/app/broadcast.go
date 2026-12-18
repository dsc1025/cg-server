package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
)

func (s *server) broadcast(a game.Audience, enqueue func(*protocol.Batch) bool) int {
	delivered := 0
	for _, slot := range s.slots {
		p := s.links[slot]
		if p.entry.Closing || !p.entry.Owns(p.owner) || p.recipient.ID != p.entry.ID || !a.Includes(p.recipient) {
			continue
		}
		if !enqueue(&p.batch) {
			p.entry.Closing = true
			continue
		}
		delivered++
	}
	return delivered
}
