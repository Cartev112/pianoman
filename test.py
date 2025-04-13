import csv
import matplotlib.pyplot as plt
import math

# Load CSV data
csv_file = "test.csv"  # Ensure this file exists
times = []
midi_notes = []

current_time = 0  # Start from zero

with open(csv_file, newline='') as csvfile:
    reader = csv.DictReader(csvfile)
    
    for row in reader:
        # Convert frequency back to MIDI note
        frequency = float(row['frequency'])
        midi_note = round(69 + 12 * math.log2(frequency / 440.0))
        
        # Get duration (time between events)
        duration = float(row['duration'])  # Ensure 'duration' column exists
        
        # Store absolute time and MIDI note
        times.append(current_time)
        midi_notes.append(midi_note)

        # Increment current time
        current_time += duration

# Plot the MIDI events
plt.figure(figsize=(10, 5))
plt.scatter(times, midi_notes, marker='o', color='blue', alpha=0.7)

# Labels and title
plt.xlabel("Time (ms)")
plt.ylabel("MIDI Note Number")
plt.title("MIDI Events Over Time")
plt.grid(True)

# Show plot
plt.show()
