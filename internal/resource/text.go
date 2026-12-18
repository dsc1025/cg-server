package resource

import (
	"bytes"
	"errors"
	"fmt"
	"os"
	"unicode/utf8"

	"golang.org/x/text/encoding"
	"golang.org/x/text/encoding/simplifiedchinese"
	"golang.org/x/text/encoding/traditionalchinese"
)

type Charset uint8

const (
	UTF8 Charset = iota
	CP950
	CP936
)

func Decode(data []byte, charset Charset) ([]byte, error) {
	var converter encoding.Encoding
	switch charset {
	case UTF8:
		if utf8.Valid(data) {
			return data, nil
		}
		return nil, errors.New("invalid UTF-8")
	case CP950:
		return decode950(data)
	case CP936:
		converter = simplifiedchinese.GBK
	default:
		return nil, errors.New("unknown character set")
	}
	result, e := converter.NewDecoder().Bytes(data)
	if e != nil || bytes.ContainsRune(result, utf8.RuneError) {
		return nil, errors.New("invalid legacy text")
	}
	return result, nil
}

// glibc CP950 reserves C6A1 through C8FE for private use. Big5-HKSCS assigns other runes there.
func decode950(data []byte) ([]byte, error) {
	var out bytes.Buffer
	decoder := traditionalchinese.Big5.NewDecoder()
	flush := func(part []byte) error {
		if len(part) == 0 {
			return nil
		}
		b, e := decoder.Bytes(part)
		if e != nil || bytes.ContainsRune(b, utf8.RuneError) {
			return errors.New("invalid CP950 text")
		}
		out.Write(b)
		return nil
	}
	start := 0
	for i := 0; i < len(data); i++ {
		lead := data[i]
		if lead < 128 {
			continue
		}
		if i+1 == len(data) || lead < 0xa1 || lead > 0xf9 {
			return nil, errors.New("invalid CP950 lead")
		}
		trail := data[i+1]
		column := int(trail) - 0x40
		if trail >= 0xa1 && trail <= 0xfe {
			column = int(trail) - 0x62
		} else if trail < 0x40 || trail > 0x7e {
			return nil, errors.New("invalid CP950 trail")
		}
		if lead == 0xc6 && trail >= 0xa1 || lead == 0xc7 || lead == 0xc8 {
			if e := flush(data[start:i]); e != nil {
				return nil, e
			}
			out.WriteRune(0xf6b1 + rune((int(lead)-0xc6)*157+column-63))
			start = i + 2
		}
		i++
	}
	if e := flush(data[start:]); e != nil {
		return nil, e
	}
	return out.Bytes(), nil
}

func Field(data []byte, cs Charset, capacity int) (string, error) {
	data, _, _ = bytes.Cut(data, []byte{0})
	decoded, e := Decode(data, cs)
	if e != nil {
		return "", e
	}
	if len(decoded) >= capacity {
		return "", errors.New("converted field exceeds capacity")
	}
	return string(decoded), nil
}
func ReadText(path string) ([]byte, error) {
	b, err := os.ReadFile(path)
	if err != nil {
		return nil, err
	}
	b = bytes.TrimPrefix(b, []byte("\xef\xbb\xbf"))
	if !utf8.Valid(b) {
		line := 1
		for part := range bytes.SplitSeq(b, []byte{'\n'}) {
			if !utf8.Valid(part) {
				return nil, fmt.Errorf("%s:%d: invalid UTF-8", path, line)
			}
			line++
		}
	}
	return b, nil
}
