package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
)

type submitSave func(session.ID, character.Key) bool

func reports(policy *session.Policy, warning string, save submitSave) map[string]handler {
	return map[string]handler{
		"client_timing": func(q request) (outcome, []byte) {
			m := &q.entry.Clock
			m.Duration = protocol.Timing(protocol.Field(q.fields, 1))
			m.Seconds = uint32(q.now.Unix())
			m.Micros = uint32(q.now.Nanosecond() / 1000)
			return handled, nil
		},
		"client_clock": func(q request) (outcome, []byte) {
			q.entry.ClockReport(*policy, uint32(q.now.Unix()))
			return handled, nil
		},
		"client_report": func(q request) (outcome, []byte) {
			if q.entry.Report(*policy, protocol.Integer(protocol.Field(q.fields, 1))) {
				b := []byte("Zd " + protocol.Escape(warning) + " \n")
				if len(b) < 1024 {
					return handled, b
				}
			}
			return handled, nil
		},
		"logout": func(q request) (outcome, []byte) {
			e := q.entry
			switch e.Phase() {
			case session.Connected, session.Closed:
				return handled, nil
			case session.Online:
				if save == nil {
					return failed, nil
				}
				if !save(e.ID, e.Owner()) {
					return handled, []byte("HMNy failed Cannot\\Ssave \n")
				}
				if e.Phase() == session.Online {
					e.Logout()
				}
				return handled, nil
			default:
				return handled, []byte("HMNy failed Not\\SLogged\\Sin\\n \n")
			}
		},
	}
}
