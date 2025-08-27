#!/usr/bin/env python3
import csv
import sys

# --- Configuration ---
input_csv_file = "wewillrockyou2.csv"
output_array_name = "wewillrockyouSong" # Name of the array in the C++ code
# -------------------

def csv_to_arduino_array(input_csv, array_name):
    """
    Reads a CSV file with columns 'start_time_ms', 'frequency', 'duration_ms', 'column'
    and prints a C++ PROGMEM array definition.
    """
    try:
        with open(input_csv, mode='r', newline='') as csvfile:
            reader = csv.reader(csvfile)
            header = next(reader) # Read and discard the header row

            print(f"// Data generated from {input_csv_file}")
            print(f"const SongNote {array_name}[] PROGMEM = {{")

            row_count = 0
            for row in reader:
                try:
                    # Ensure columns exist and extract data
                    start_time_ms = int(row[0])
                    frequency = int(float(row[1])) # Convert frequency to int
                    duration_ms = int(row[2])
                    column = int(row[3])

                    # Print the formatted C++ struct initialization
                    print(f"  {{ {start_time_ms}, {frequency}, {duration_ms}, {column} }},")
                    row_count += 1
                except (IndexError, ValueError) as e:
                    print(f"Warning: Skipping malformed row {reader.line_num}: {row} - Error: {e}", file=sys.stderr)
                    continue

            print(f"}}; // End of {array_name}")
            print("")
            print(f"// Calculate the number of notes in the song array")
            print(f"const int {array_name}Length = sizeof({array_name}) / sizeof(SongNote); // Total: {row_count} notes")

            print(f"\nSuccessfully processed {row_count} data rows.")

    except FileNotFoundError:
        print(f"Error: Input CSV file not found at {input_csv}", file=sys.stderr)
        sys.exit(1)
    except Exception as e:
        print(f"An unexpected error occurred: {e}", file=sys.stderr)
        sys.exit(1)

# --- Main execution ---
if __name__ == "__main__":
    csv_to_arduino_array(input_csv_file, output_array_name)
