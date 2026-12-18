package protocol

import (
	"bytes"
	"unicode/utf8"
)

type Stream struct {
	input    []byte
	mode     byte
	wire     Wire
	Upstream bool
}

const (
	plain      = 1
	compressed = 2
	binaryMode = 3
)

func (s *Stream) Append(b []byte) error {
	if len(b) > 0x8000-len(s.input) {
		return ErrFrame
	}
	s.input = append(s.input, b...)
	return nil
}
func (s *Stream) Next() ([]byte, error) {
	if len(s.input) == 0 {
		return nil, nil
	}
	if s.mode == 0 {
		b := s.input
		if !s.Upstream && b[0] != 0 && b[0]&7 == 0 {
			if len(b) < 2 {
				return nil, nil
			}
			if b[1] == 0 {
				s.mode = binaryMode
			}
		}
		if s.mode == 0 {
			header := []byte("XCNY \n")
			n := min(len(b), len(header))
			if bytes.Equal(b[:n], header[:n]) {
				if n < len(header) {
					return nil, nil
				}
				s.mode = compressed
				s.input = b[n:]
			} else {
				s.mode = plain
			}
		}
	}
	var line []byte
	var n int
	var err error
	if s.mode == binaryMode {
		line, n, err = s.wire.Next(s.input)
		if !utf8.Valid(line) {
			return nil, ErrFrame
		}
	} else {
		line, n, err = Line(s.input, s.Upstream)
	}
	if err != nil || n == 0 {
		if len(s.input) >= 0x8000 {
			return nil, ErrFrame
		}
		return nil, err
	}
	s.input = s.input[n:]
	return line, nil
}
func (s *Stream) Encode(data, dict []byte, authorized bool) ([]byte, error) {
	if s.mode == binaryMode {
		out, err := s.wire.Encode(data)
		if err == nil && authorized {
			s.wire.Authorize(len(s.input))
		}
		return out, err
	}
	if s.mode == compressed && len(data) >= 64 {
		return Compress(data, dict)
	}
	return data, nil
}
func (s *Stream) Registration() bool { return s.wire.Registration() }

func (s *Stream) Available() int { return 0x8000 - len(s.input) }
func (s *Stream) Buffered() int  { return len(s.input) }
