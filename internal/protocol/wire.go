package protocol

import (
	"bytes"
	"encoding/binary"
	"errors"
	"strings"
)

var ErrFrame = errors.New("invalid wire frame")

const MaxFrame = 0x4000

type Wire struct {
	rx, tx                            [16]byte
	account, password                 string
	started, registration, authorized bool
	buffered                          int
}

func (w *Wire) Registration() bool { return w.registration }
func (w *Wire) Authorize(pending int) {
	if !w.authorized {
		w.authorized = true
		w.buffered = max(0, pending)
	}
}
func initialReceive() [16]byte {
	return [16]byte{0xba, 0x42, 0x5d, 0x13, 0x98, 0xbf, 0x47, 0x39, 0x85, 0x04, 0x1a, 0x0f, 0x5e, 0x4c, 0x9f, 0x25}
}
func (w *Wire) Next(input []byte) ([]byte, int, error) {
	if len(input) < 2 {
		return nil, 0, nil
	}
	le := binary.LittleEndian
	n := int(le.Uint16(input))
	if w.registration || n < 8 || n > MaxFrame || n%8 != 0 {
		return nil, 0, ErrFrame
	}
	if len(input) < n+2 {
		return nil, 0, nil
	}
	if !w.started {
		w.rx = initialReceive()
		w.tx = [16]byte{0xa7, 0x8b, 0x76, 0x1b, 0xf9, 0x7e, 0x95, 0x25, 0xb8, 0xbf, 0xb1, 0x0f, 0x46, 0xea, 0x39, 0x30}
	}
	frame := bytes.Clone(input[2 : n+2])
	crypt(frame, w.rx, true)
	used := int(le.Uint16(frame[n-2:]))
	if used < 2 || used > n-2 || n-used > 9 {
		return nil, 0, ErrFrame
	}
	end := bytes.IndexByte(frame[1:used], '\n')
	if end < 0 || bytes.IndexByte(frame[1:2+end], 0) >= 0 {
		return nil, 0, ErrFrame
	}
	copy(w.rx[:], frame[:used])
	p := frame[1 : 2+end]
	if w.authorized && w.buffered == 0 {
		opcode(p, w.account, w.password, true)
	} else {
		opcode(p, defaultFirst, defaultSecond, true)
	}
	if !w.started {
		switch {
		case bytes.HasPrefix(p, []byte("RegisterInfo ")), bytes.HasPrefix(p, []byte("RegisterAccount ")):
			w.registration = true
		case bytes.HasPrefix(p, []byte("JFVf ")):
			parts := strings.SplitN(string(p), " ", 5)
			if len(parts) != 5 {
				return nil, 0, ErrFrame
			}
			w.password, w.account = Unescape(parts[2]), Unescape(parts[3])
			if len(w.password) == 0 || len(w.account) == 0 || len(w.password) >= 52 || len(w.account) >= 52 {
				return nil, 0, ErrFrame
			}
		default:
			return nil, 0, ErrFrame
		}
		w.started = true
	}
	w.buffered = max(0, w.buffered-n-2)
	return p, n + 2, nil
}
func (w *Wire) Encode(lines []byte) ([]byte, error) {
	key := w.tx
	var out []byte
	for len(lines) > 0 {
		length := bytes.IndexByte(lines, '\n') + 1
		if length == 0 || length > MaxFrame-2 {
			return nil, ErrFrame
		}
		size := (length + 9) &^ 7
		raw := make([]byte, size+2)
		binary.LittleEndian.PutUint16(raw, uint16(size))
		body := raw[2:]
		copy(body, lines[:length])
		if w.registration {
			opcode(body, defaultFirst, defaultSecond, false)
		} else {
			opcode(body, w.account, w.password, false)
		}
		binary.LittleEndian.PutUint16(body[size-2:], uint16(length))
		prev := key
		copy(key[:], body[:length])
		crypt(body, prev, false)
		out = append(out, raw...)
		lines = lines[length:]
	}
	w.tx = key
	return out, nil
}
