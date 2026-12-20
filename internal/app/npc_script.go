package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"strconv"
	"strings"
	"time"
)

type eventFrame struct {
	pc, depth int
	skip, alt uint32
	match     bool
}

type eventCursor struct {
	eventFrame
	stack      [2]eventFrame
	depthCalls int
}

type eventScript struct {
	eventCursor
	lines   []string
	history []eventCursor
	labels  map[int]string
}

type eventRun struct {
	*server
	p    *link
	v    *player
	n    *game.NPC
	now  time.Time
	chat string
	out  strings.Builder
}

func eventLine(raw string) (string, bool) {
	if len(raw) >= 1023 {
		return "", false
	}
	var b strings.Builder
	quoted := false
	for i := 0; i < len(raw); i++ {
		c := raw[i]
		if c == '\r' || c == 0 || !quoted && c == '#' {
			break
		}
		if !quoted && (c == ' ' || c == '\t') {
			continue
		}
		if quoted && c == '\\' && i+1 < len(raw) && (raw[i+1] == '"' || raw[i+1] == '\\') {
			b.WriteString(raw[i : i+2])
			i++
			continue
		}
		if c == '"' {
			quoted = !quoted
		}
		if !quoted && c >= 'A' && c <= 'Z' {
			c += 'a' - 'A'
		}
		b.WriteByte(c)
	}
	return b.String(), !quoted
}

func eventLabel(text string) (int, bool) {
	for _, prefix := range []string{"prev_", "next_", "select["} {
		id, ok := strings.CutPrefix(text, prefix)
		if !ok {
			continue
		}
		button := 16
		if prefix == "next_" {
			button = 32
		} else if prefix == "select[" {
			opt, tail, found := strings.Cut(id, "]_")
			num, err := strconv.Atoi(opt)
			if !found || err != nil || num < 1 || num > 8 {
				return 0, false
			}
			id, button = tail, -num
		}
		_, err := strconv.ParseUint(id, 10, 31)
		return button, err == nil
	}
	return 0, false
}

func (r *eventRun) execute(e *eventScript, resume int) string {
	r.run(e, resume)
	return r.out.String()
}

func (e *eventScript) houseAction() (string, int) {
	for i := e.pc; i < len(e.lines); i++ {
		next, valid := eventLine(e.lines[i])
		if !valid {
			break
		}
		if next == "" {
			continue
		}
		if strings.HasPrefix(next, "sethouse") {
			return next, i + 1
		}
		break
	}
	return "", e.pc
}

func (r *eventRun) run(e *eventScript, resume int) {
	target := e.labels[resume]
	replay := resume == 16 && target == ""
	if replay {
		if len(e.history) < 2 {
			return
		}
		e.history = e.history[:len(e.history)-1]
		e.eventCursor = e.history[len(e.history)-1]
	} else if target != "" {
		e.eventFrame = eventFrame{}
	}
	selected := resume > 0 && target == ""
	started, block := selected, false
	e.match = true
	rewinds := 64
	for e.pc < len(e.lines) {
		line, valid := eventLine(e.lines[e.pc])
		e.pc++
		if !valid {
			return
		}
		if line == "" {
			continue
		}
		if target != "" {
			if strings.HasPrefix(line, target) {
				target = ""
				selected = true
			}
			continue
		}
		if len(line) > 2 && (line[0] == '*' || line[0] == '$') && line[len(line)-1] == line[0] {
			continue
		}
		if strings.HasSuffix(line, ":") {
			if button, ok := eventLabel(strings.TrimSuffix(line, ":")); ok {
				if started {
					return
				}
				if !block && resume == 0 && button > 0 {
					selected = true
				}
				continue
			}
		}
		if cond, ok := strings.CutPrefix(line, "block"); ok {
			if selected {
				return
			}
			block = true
			selected, valid = r.condition(cond, false)
			if !valid {
				return
			}
			continue
		}
		if !selected {
			continue
		}
		started = true
		if cond, ok := strings.CutPrefix(line, "if"); ok {
			if e.depth >= 32 || cond == "" {
				return
			}
			pass := false
			if e.skip == 0 && e.match {
				pass, valid = r.condition(cond, true)
				if !valid {
					return
				}
			}
			if !pass {
				e.skip |= 1 << e.depth
			}
			e.depth++
			continue
		}
		if line == "else" || line == "endif" {
			if e.depth == 0 {
				return
			}
			bit := uint32(1) << (e.depth - 1)
			if line == "else" {
				if e.alt&bit != 0 {
					return
				}
				e.alt |= bit
				e.skip ^= bit
			} else {
				e.skip &^= bit
				e.alt &^= bit
				e.depth--
			}
			continue
		}
		if e.skip != 0 {
			continue
		}
		response := false
		for _, name := range []string{"window_yes", "window_no", "window_ok", "windowyes", "windowno", "windowok"} {
			if cond, ok := strings.CutPrefix(line, name); ok {
				response = true
				e.match = resume == 4 && strings.HasSuffix(name, "yes") || resume == 8 && strings.HasSuffix(name, "no") || resume == 1 && strings.HasSuffix(name, "ok")
				if e.match {
					e.match, valid = r.condition(cond, false)
					if !valid {
						return
					}
				}
				break
			}
		}
		if response || !e.match {
			continue
		}
		switch {
		case line == "endblock":
			return
		case strings.HasPrefix(line, "gosub"):
			if e.depthCalls == len(e.stack) || len(line) == 5 || strings.Contains(line[5:], "$") {
				return
			}
			e.stack[e.depthCalls] = e.eventFrame
			e.depthCalls++
			e.eventFrame = eventFrame{pc: e.pc, match: true}
			target = "$" + line[5:] + "$"
		case line == "return":
			if e.depthCalls == 0 || rewinds == 0 {
				return
			}
			rewinds--
			e.depthCalls--
			e.eventFrame = e.stack[e.depthCalls]
		case strings.HasPrefix(line, "gotof"), strings.HasPrefix(line, "gotob"):
			if len(line) == 5 || strings.Contains(line[5:], "*") {
				return
			}
			if line[4] == 'b' {
				if rewinds == 0 {
					return
				}
				rewinds--
				e.pc = 0
			}
			e.eventFrame = eventFrame{pc: e.pc, match: true}
			target = "*" + line[5:] + "*"
		case strings.HasPrefix(line, "window"), strings.HasPrefix(line, "endwindow"), strings.HasPrefix(line, "gawindow"), strings.HasPrefix(line, "gaendwindow"):
			r.window(e, line, replay)
			return
		default:
			if strings.HasPrefix(line, "addgold-") {
				if next, pc := e.houseAction(); next != "" {
					gold := r.v.login.State.Gold
					charge := eventRun{server: r.server, v: r.v, now: r.now}
					if !charge.action(line) || !r.action(next) {
						r.v.login.State.Gold = gold
						return
					}
					r.out.WriteString(charge.out.String())
					e.pc = pc
					continue
				}
			}
			if !r.action(line) {
				return
			}
		}
	}
}
