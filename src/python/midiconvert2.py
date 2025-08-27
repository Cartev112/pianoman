#!/usr/bin/env python3
import mido
import csv
import math
import sys
import collections # Needed for deque

# Define the input MIDI file path
# Make sure this path is correct for your system
file = r"C:\Users\cwhit\OneDrive\Desktop\piano man\basketcasemidi.mid"
# Define the desired output CSV file path
output_file = "basketcase.csv"



def midi_to_buzzer_data(midi_file, output_csv, num_columns=4):
    tempos_found_details = []
    """
    Converts a MIDI file to a CSV format containing frequency, duration (in milliseconds),
    and assigned column for buzzer playback.

    Args:
        midi_file (str): Path to the input MIDI file.
        output_csv (str): Path to the output CSV file.
        num_columns (int): Number of columns/buzzers to distribute notes across.
    """
    try:
        mid = mido.MidiFile(midi_file)
    except FileNotFoundError:
        print(f"Error: MIDI file not found at {midi_file}", file=sys.stderr)
        sys.exit(1)
    except Exception as e:
        print(f"Error loading MIDI file: {e}", file=sys.stderr)
        sys.exit(1)

    ticks_per_beat = mid.ticks_per_beat
    if not ticks_per_beat:
        print("Warning: MIDI file has no ticks_per_beat specified. Assuming 480.", file=sys.stderr)
        ticks_per_beat = 480 # A common default

    tempo = 500000  # Default MIDI tempo (microseconds per beat)

    # Use a dictionary where values are deques (double-ended queues)
    # This handles overlapping notes correctly (multiple instances of the same note playing)
    # Key: MIDI note number, Value: deque of start times (in milliseconds)
    active_notes = collections.defaultdict(collections.deque)

    output_events = []
    current_time_ms = 0.0 # Keep track of absolute time in MILLISECONDS

    print(f"Processing MIDI file: {midi_file}")
    print(f"Ticks per beat: {ticks_per_beat}")

    track_count = 0
    for i, track in enumerate(mid.tracks):
        track_count += 1
        print(f"Processing Track {i}: {track.name} ({len(track)} messages)")
        # Reset time for each track IF the MIDI is Type 2 (independent tracks)
        # For Type 0 and 1 (most common), time is cumulative across tracks.
        # Mido handles delta times correctly, so we don't reset current_time_ms here
        # unless specifically needed for Type 2 interpretation.

        for msg in track:
            # Calculate delta time in milliseconds
            delta_seconds = mido.tick2second(msg.time, ticks_per_beat, tempo)
            delta_ms = delta_seconds * 1000.0
            current_time_ms += delta_ms

            if msg.type == 'set_tempo':
                tempo = msg.tempo
                bpm = 60000000.0 / tempo # Calculate BPM
                ms_per_beat = tempo / 1000.0
                # Record the tempo and the time it occurred
                tempos_found_details.append({'time_ms': current_time_ms, 'tempo_us': tempo, 'bpm': bpm, 'ms_per_beat': ms_per_beat})
                print(f"  Tempo changed to {tempo} us/beat ({bpm:.2f} BPM) at time {current_time_ms / 1000.0:.3f}s")

            elif msg.type == 'note_on' and msg.velocity > 0:
                # Append the start time to the deque for this note
                active_notes[msg.note].append(current_time_ms)
                # print(f"  Note On: {msg.note} at {current_time_ms / 1000.0:.3f}s") # Debug

            elif msg.type == 'note_off' or (msg.type == 'note_on' and msg.velocity == 0):
                # Check if this note has active start times
                if msg.note in active_notes and active_notes[msg.note]:
                    # Get the EARLIEST start time for this note instance (FIFO)
                    start_time_ms = active_notes[msg.note].popleft()
                    duration_ms = current_time_ms - start_time_ms

                    # Ensure duration is not negative (can happen with timing quirks)
                    if duration_ms < 0:
                        # print(f"Warning: Negative duration encountered for note {msg.note}. Setting to 0.") # Debug
                        duration_ms = 0

                    # Calculate frequency
                    # MIDI note 69 = A4 = 440 Hz
                    try:
                        frequency = 440.0 * (2.0 ** ((msg.note - 69.0) / 12.0))
                    except OverflowError:
                         print(f"Warning: Overflow calculating frequency for note {msg.note}. Skipping event.")
                         continue # Skip this event if frequency calculation fails

                    output_events.append({
                        'note': msg.note, # Keep note number for column assignment logic
                        'frequency': frequency,
                        'duration_ms': int(round(duration_ms)),
                        'start_time_ms': int(round(start_time_ms))
                    })
                    # print(f"  Note Off: {msg.note} at {current_time_ms / 1000.0:.3f}s, Start: {start_time_ms / 1000.0:.3f}s, Dur: {duration_s:.3f}s") # Debug

                #else:
                    # This can happen if a note_off appears without a preceding note_on
                    # print(f"Warning: Note Off received for inactive note {msg.note} at {current_time_ms / 1000.0:.3f}s") # Debug


    # --- Post-processing ---
    print(f"\n--- Tempo Analysis for {midi_file} ---")
    if not tempos_found_details:
        # If no set_tempo message, use MIDI default
        default_tempo_us = 500000
        default_bpm = 60000000.0 / default_tempo_us
        default_ms_per_beat = default_tempo_us / 1000.0
        print(f"No 'set_tempo' messages found. Assuming MIDI default:")
        print(f"  Tempo: {default_tempo_us} us/beat")
        print(f"  BPM: {default_bpm:.2f}")
        print(f"  Milliseconds Per Beat: {default_ms_per_beat:.1f}")
        # Use this default value for the Arduino constant
        first_ms_per_beat = default_ms_per_beat
    else:
        # Print all tempos found
        for tempo_info in tempos_found_details:
            print(f"  At {tempo_info['time_ms']/1000.0:.3f}s: {tempo_info['tempo_us']} us/beat ({tempo_info['bpm']:.2f} BPM) -> {tempo_info['ms_per_beat']:.1f} ms/beat")
        # Usually, the first tempo is the most relevant for the overall feel
        first_ms_per_beat = tempos_found_details[0]['ms_per_beat']
        print(f"\n  >>> Recommended ms_per_beat for Arduino (based on first tempo): {first_ms_per_beat:.0f}") # Round to nearest integer for Arduino unsigned long

    print("------------------------------------")
    # --- End Tempo Analysis ---


    # 1. Sort events by start time - crucial for correct playback order and column assignment
    output_events.sort(key=lambda x: x['start_time_ms'])
    print(f"\nTotal notes processed: {len(output_events)}")

    # 2. Assign columns based on the sorted events
    if not output_events:
        print("No note events found in the MIDI file.")
    else:
        print(f"Assigning columns (max {num_columns})...")
        # Assign columns directly based on note number
        for curr_event in output_events:
             curr_event['column'] = curr_event['note'] % num_columns

    # 3. Write to CSV
    print(f"Writing data to {output_csv}...")
    try:
        with open(output_csv, mode='w', newline='') as csvfile:
            # Define the fields we want in the final CSV output
            fieldnames = ['start_time_ms', 'frequency', 'duration_ms', 'column']
            writer = csv.DictWriter(csvfile, fieldnames=fieldnames)

            writer.writeheader()
            for event in output_events:
                # Create a dictionary containing only the required fields for the row
                row_data = {
                    'start_time_ms': event['start_time_ms'],
                    'frequency': event['frequency'],
                    'duration_ms': event['duration_ms'],
                    # Use .get() with a default in case column assignment failed for some reason
                    'column': event.get('column', 0)
                }
                writer.writerow(row_data)
    except IOError as e:
        print(f"Error writing to CSV file {output_csv}: {e}", file=sys.stderr)
        sys.exit(1)
    except Exception as e:
        print(f"An unexpected error occurred during CSV writing: {e}", file=sys.stderr)
        sys.exit(1)

    print(f"\nSuccessfully processed {len(output_events)} note events and saved to {output_csv}")

# --- Main execution ---
if __name__ == "__main__":
    # You can optionally take filenames from command line arguments
    # midi_input = sys.argv[1] if len(sys.argv) > 1 else file
    # csv_output = sys.argv[2] if len(sys.argv) > 2 else output_file

    midi_input = file # Use the hardcoded file path for now
    csv_output = output_file # Use the hardcoded output path

    midi_to_buzzer_data(midi_input, csv_output, num_columns=4) # Specify 4 columns