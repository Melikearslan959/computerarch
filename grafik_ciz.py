import pandas as pd
import matplotlib.pyplot as plt
import matplotlib
import os

# Visualization engine setup
matplotlib.use('TkAgg')

def plot_graphs():
    # 1) Latency Graph
    if os.path.exists("latency.csv"):
        try:
            df_lat = pd.read_csv("latency.csv")
            if not df_lat.empty:
                plt.figure(figsize=(10, 4))
                plt.plot(df_lat.iloc[:, 1], marker='o', color='b', label='Latency')
                plt.title("SET Operation Latency")
                plt.xlabel("Operation ID")
                plt.ylabel("Time (ms)")
                plt.grid(True)
                plt.legend()
                print("Latency graph is ready.")
            else:
                print("latency.csv is empty.")
        except Exception as e:
            print(f"Latency error: {e}")
    else:
        print("latency.csv not found.")

    # 2) Throughput Graph
    if os.path.exists("throughput.csv"):
        try:
            df_tp = pd.read_csv("throughput.csv")
            if not df_tp.empty:
                plt.figure(figsize=(10, 4))
                plt.plot(df_tp.iloc[:, 1], color='r', label='Throughput')
                plt.title("Throughput (ops/sec)")
                plt.xlabel("Time (sec)")
                plt.ylabel("Operation Count")
                plt.grid(True)
                plt.legend()
                print("Throughput graph is ready.")
        except Exception as e:
            print(f"Throughput error: {e}")

    # 3) Failover Graph
    if os.path.exists("failover.csv"):
        try:
            df_fail = pd.read_csv("failover.csv")
            if not df_fail.empty:
                fail_values = df_fail.iloc[:, -1]
                plt.figure(figsize=(10, 4))
                plt.plot(fail_values, marker='s', color='g', label='Failover Time')
                plt.title("Failover Time Analysis (ms)")
                plt.ylabel("Time (ms)")
                plt.xlabel("Failure Count")
                plt.grid(True)
                plt.legend()
                print("Failover graph is ready.")
            else:
                print("failover.csv is empty.")
        except Exception as e:
            print(f"Failover error: {e}")
    else:
        print("failover.csv not found yet.")

    # Keep all graphs on screen
    plt.show()

if __name__ == "__main__":
    plot_graphs()