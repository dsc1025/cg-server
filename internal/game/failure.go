package game

import (
	"errors"
	"fmt"
	"io"
)

type FailureKind uint8

const (
	InternalFailure FailureKind = iota
	BusinessRejection
	ProtocolFailure
	StorageFailure
)

// Failure is classified at the use-case boundary. Only the owner decides cleanup.
type Failure struct {
	Kind  FailureKind
	Op    string
	Cause error
}

func (f *Failure) Error() string { return fmt.Sprintf("%s: %v", f.Op, f.Cause) }
func (f *Failure) Unwrap() error { return f.Cause }

var (
	ErrOutcomeUnknown = errors.New("outcome unknown")
	ErrWriteStopped   = errors.New("write stopped before execution")
)

// LogFailure excludes job payloads, operation strings and underlying error text.
func (r Result[J, R]) LogFailure(out io.Writer) error {
	if r.Err == nil {
		return nil
	}
	kind := "internal"
	var f *Failure
	if errors.As(r.Err, &f) {
		switch f.Kind {
		case ProtocolFailure:
			kind = "protocol"
		case BusinessRejection:
			kind = "business"
		case StorageFailure:
			kind = "storage"
		}
	}
	_, err := fmt.Fprintf(out, "kind=%s generation=%d task=%d uncertain=%t\n", kind, r.Generation, r.Task, errors.Is(r.Err, ErrOutcomeUnknown))
	return err
}
