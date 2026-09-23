import time
import wmi
import subprocess
from detection import find_pid_from_game, KNOWN_GAMES
def track_amd_gpu():
    print("Connecting to Windows Performance Counters...")
    # Initialize the WMI interface
    w = wmi.WMI()
    
    print("\nTracking AMD GPU (Press Ctrl+C to exit)...")
    print("-" * 40)
    
    try:
        while True:
            # Query Windows for active GPU engine utilization
            gpu_engines = w.Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine()
            
            # Filter and grab the maximum load from active 3D rendering engines
            gpu_usage = 0
            for engine in gpu_engines:
                if "engtype_3D" in engine.Name:
                    gpu_usage = max(gpu_usage, int(engine.UtilizationPercentage))
            
            print(f"GPU Utilization: {gpu_usage}%", end="\r", flush=True)
            time.sleep(1.0)
            
    except KeyboardInterrupt:
        print("\n\nTracking stopped successfully.")


result_new = subprocess.run(
    ["typeperf", r"\GPU Engine(*)\Utilization Percentage", "-sc", "1"],
    capture_output=True,
    text=True
)

lines = result_new.stdout.splitlines()
header_length = lines[1].split(",")
data_length = lines[2].split(",")

#print(len(header_length), len(data_length)) # they match 

def get_gpu_utilization(stdout_text, target_pid):
    valid_lines = [line for line in stdout_text.splitlines() if line.startswith('"')]

    if len(valid_lines) < 2:
        return None

    header = valid_lines[0].split(",")
    data = valid_lines[1].split(",")

    if len(header) != len(data):
        return None

    utilizations = []
    pid_marker = f"pid_{target_pid}_"

    for i, col_name in enumerate(header):
        if pid_marker in col_name and "engtype_3D" in col_name:
            raw_val = data[i].strip('"')
            try:
                utilizations.append(float(raw_val))
            except ValueError:
                continue

    if not utilizations:
        return None
    print(len(utilizations))
    return max(utilizations)

target_test_pid = "8852"
peak_util = get_gpu_utilization(result_new.stdout, target_test_pid)
#print(f"Peak 3D Utilization for PID {target_test_pid}: {peak_util}%")


wmi_conn =  wmi.WMI()
game_pid = find_pid_from_game(KNOWN_GAMES)
peak_utilization = get_gpu_utilization(result_new.stdout, game_pid)
#print(f"Test 3D Utilization for PID {game_pid}: {peak_utilization}%")
print(get_gpu_utilization(result_new.stdout, 13292))