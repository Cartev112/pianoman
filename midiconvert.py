#!/usr/bin/env python3
import mido
import csv
import math
import sys


file = r"C:\Users\cwhit\OneDrive\Desktop\piano man\basketcasemidi.mid"
def assignColumn(notes, num_columns=4):
    if not notes:
        return []

    assigned = []
    current_column = 0

    for i in range(len(notes)):
        if i > 0:
            if notes[i] > notes[i - 1]:
                current_column = (current_column + 1) % num_columns
            elif notes[i] < notes[i - 1]:
                current_column = (current_column - 1) % num_columns

        assigned.append((notes[i], current_column))
    
    return assigned

def midi_to_buzzer_data(midi_file, output_csv):
    mid = mido.MidiFile(midi_file)
    ticks_per_beat = mid.ticks_per_beat
    tempo = 500000  # Default tempo
    active_notes = {}
    output_events = []
    current_time = 0.0
    note_sequence = []  # Store sequence of played notes

    for msg in mid:
        delta_ms = mido.tick2second(msg.time, ticks_per_beat, tempo) * 1000
        current_time += delta_ms
        
        if msg.type == 'set_tempo':
            tempo = msg.tempo
        
        if msg.type == 'note_on' and msg.velocity > 0:
            active_notes[msg.note] = current_time
            note_sequence.append(msg.note)  # Track note order
        
        if msg.type == 'note_off' or (msg.type == 'note_on' and msg.velocity == 0):
            if msg.note in active_notes:
                start_time = active_notes[msg.note]
                duration = current_time - start_time
                frequency = 440.0 * (2 ** ((msg.note - 69) / 12.0))
                output_events.append({'note': msg.note, 'frequency': frequency, 'duration': duration})
                del active_notes[msg.note]
    
    # Assign columns to notes
    note_column_mapping = assignColumn(note_sequence)
    
    for event in output_events:
        for note, column in note_column_mapping:
            if event['note'] == note:
                event['column'] = column
                break
    
    with open(output_csv, mode='w', newline='') as csvfile:
        fieldnames = ['frequency', 'duration', 'column']
        writer = csv.DictWriter(csvfile, fieldnames=fieldnames)
        writer.writeheader()
        for event in output_events:
            writer.writerow({'frequency': event['frequency'], 'duration': event['duration'], 'column': event['column']})
    
    print(f"Processed {len(output_events)} events and saved to {output_csv}")

    


midi_to_buzzer_data(file, "test.csv")
