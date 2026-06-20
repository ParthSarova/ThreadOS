/*
 * ============================================================
 *  ThreadOS - Virtual Operating System Thread Registry
 *  B.Tech CSE 2025-29 | DSA with CPP | Semester II | Problem 48
 * ============================================================
 *
 *  FEATURES & DATA STRUCTURES USED:
 *  1. Task Database     -> AVL Tree (balanced BST for O(log n) search/insert)
 *  2. Context Switch    -> Stack (LIFO - save/restore process state)
 *  3. Processor Line    -> Queue (FIFO - tasks wait in arrival order)
 *  4. Task Check        -> Binary Search (on sorted authorized IDs array)
 *  5. Priority Sorter   -> Max-Heap / Priority Queue
 *  6. Process Map       -> Directed Graph (Adjacency List)
 *  7. Quick Release     -> Topological Sort (on dependency graph)
 *  8. Core Balancer     -> Min-Heap (assign to least busy core)
 * ============================================================
 */

#include <iostream>
#include <queue>
#include <stack>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <string>
#include <stdexcept>
using namespace std;

// ============================================================
//  PROCESS STRUCTURE - represents one running process/thread
// ============================================================
struct Process {
    int pid;           // unique process ID
    string name;       // process name
    int priority;      // higher = more important
    int memoryUsage;   // MB of memory used
    string state;      // "running", "paused", "waiting"

    // For priority queue comparison (max-heap by priority)
    bool operator<(const Process& other) const {
        return priority < other.priority; // lower priority = smaller
    }
};

// ============================================================
//  FEATURE 1: TASK DATABASE using AVL Tree
//  Real-world analog: Linux's Red-Black Tree in the scheduler
//  Why AVL? Stays balanced → O(log n) search, insert, delete
// ============================================================
struct AVLNode {
    Process data;
    AVLNode* left;
    AVLNode* right;
    int height;

    AVLNode(Process p) : data(p), left(nullptr), right(nullptr), height(1) {}
};

class TaskDatabase {
private:
    AVLNode* root;

    int height(AVLNode* node) {
        return node ? node->height : 0;
    }

    int balanceFactor(AVLNode* node) {
        return node ? height(node->left) - height(node->right) : 0;
    }

    void updateHeight(AVLNode* node) {
        if (node)
            node->height = 1 + max(height(node->left), height(node->right));
    }

    AVLNode* rotateRight(AVLNode* y) {
        AVLNode* x = y->left;
        AVLNode* T2 = x->right;
        x->right = y;
        y->left = T2;
        updateHeight(y);
        updateHeight(x);
        return x;
    }

    AVLNode* rotateLeft(AVLNode* x) {
        AVLNode* y = x->right;
        AVLNode* T2 = y->left;
        y->left = x;
        x->right = T2;
        updateHeight(x);
        updateHeight(y);
        return y;
    }

    AVLNode* balance(AVLNode* node) {
        updateHeight(node);
        int bf = balanceFactor(node);

        // Left-Left case
        if (bf > 1 && balanceFactor(node->left) >= 0)
            return rotateRight(node);
        // Left-Right case
        if (bf > 1 && balanceFactor(node->left) < 0) {
            node->left = rotateLeft(node->left);
            return rotateRight(node);
        }
        // Right-Right case
        if (bf < -1 && balanceFactor(node->right) <= 0)
            return rotateLeft(node);
        // Right-Left case
        if (bf < -1 && balanceFactor(node->right) > 0) {
            node->right = rotateRight(node->right);
            return rotateLeft(node);
        }
        return node;
    }

    AVLNode* insert(AVLNode* node, Process p) {
        if (!node) return new AVLNode(p);
        if (p.pid < node->data.pid)
            node->left = insert(node->left, p);
        else if (p.pid > node->data.pid)
            node->right = insert(node->right, p);
        else {
            node->data = p; // update existing
            return node;
        }
        return balance(node);
    }

    AVLNode* search(AVLNode* node, int pid) {
        if (!node || node->data.pid == pid) return node;
        if (pid < node->data.pid) return search(node->left, pid);
        return search(node->right, pid);
    }

    AVLNode* minNode(AVLNode* node) {
        while (node->left) node = node->left;
        return node;
    }

    AVLNode* remove(AVLNode* node, int pid) {
        if (!node) return nullptr;
        if (pid < node->data.pid)
            node->left = remove(node->left, pid);
        else if (pid > node->data.pid)
            node->right = remove(node->right, pid);
        else {
            if (!node->left || !node->right) {
                AVLNode* temp = node->left ? node->left : node->right;
                delete node;
                return temp;
            }
            AVLNode* successor = minNode(node->right);
            node->data = successor->data;
            node->right = remove(node->right, successor->data.pid);
        }
        return balance(node);
    }

    void inorder(AVLNode* node) {
        if (!node) return;
        inorder(node->left);
        cout << "  [PID:" << node->data.pid << "] " << node->data.name
             << " | Priority:" << node->data.priority
             << " | State:" << node->data.state
             << " | Memory:" << node->data.memoryUsage << "MB\n";
        inorder(node->right);
    }

public:
    TaskDatabase() : root(nullptr) {}

    void addProcess(Process p) {
        root = insert(root, p);
        cout << "  → Process '" << p.name << "' (PID:" << p.pid << ") added to Task Database.\n";
    }

    Process* findProcess(int pid) {
        AVLNode* node = search(root, pid);
        return node ? &node->data : nullptr;
    }

    void removeProcess(int pid) {
        root = remove(root, pid);
        cout << "  → PID:" << pid << " removed from Task Database.\n";
    }

    void displayAll() {
        cout << "  --- All Processes (sorted by PID) ---\n";
        inorder(root);
    }
};

// ============================================================
//  FEATURE 2: CONTEXT SWITCH using Stack
//  Real-world analog: CPU register save on interrupt/context switch
//  Why Stack? Last saved state = first to restore (LIFO)
// ============================================================
struct ProcessState {
    int pid;
    string name;
    int programCounter;  // which instruction it was on
    int registers[4];    // simulated CPU registers R0-R3
};

class ContextSwitcher {
private:
    stack<ProcessState> savedStates;

public:
    void saveState(ProcessState ps) {
        savedStates.push(ps);
        cout << "  → State of PID:" << ps.pid << " (" << ps.name
             << ") saved. PC=" << ps.programCounter << "\n";
    }

    ProcessState restoreState() {
        if (savedStates.empty())
            throw runtime_error("No saved states to restore!");
        ProcessState ps = savedStates.top();
        savedStates.pop();
        cout << "  → Restored state of PID:" << ps.pid << " (" << ps.name
             << ") at PC=" << ps.programCounter << "\n";
        return ps;
    }

    int savedCount() { return savedStates.size(); }
};

// ============================================================
//  FEATURE 3: PROCESSOR LINE using Queue
//  Real-world analog: Linux's run queue (CFS scheduler)
//  Why Queue? Fair FIFO ordering - first come, first served
// ============================================================
class ProcessorLine {
private:
    queue<Process> waitQueue;

public:
    void enqueue(Process p) {
        waitQueue.push(p);
        cout << "  → PID:" << p.pid << " (" << p.name << ") added to Processor Line.\n";
    }

    Process dequeue() {
        if (waitQueue.empty())
            throw runtime_error("Processor Line is empty!");
        Process p = waitQueue.front();
        waitQueue.pop();
        cout << "  → PID:" << p.pid << " (" << p.name << ") dispatched for CPU time.\n";
        return p;
    }

    bool isEmpty() { return waitQueue.empty(); }
    int size() { return waitQueue.size(); }
};

// ============================================================
//  FEATURE 4: TASK CHECK using Binary Search
//  Real-world analog: Windows Access Token / Linux UID checks
//  Why Binary Search? O(log n) verification on sorted auth list
// ============================================================
class TaskChecker {
private:
    vector<int> authorizedPIDs; // must stay sorted

public:
    void addAuthorized(int pid) {
        // Insert in sorted position
        auto pos = lower_bound(authorizedPIDs.begin(), authorizedPIDs.end(), pid);
        authorizedPIDs.insert(pos, pid);
        cout << "  → PID:" << pid << " added to authorized list.\n";
    }

    bool isAuthorized(int pid) {
        // Binary search
        int lo = 0, hi = (int)authorizedPIDs.size() - 1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            if (authorizedPIDs[mid] == pid) return true;
            else if (authorizedPIDs[mid] < pid) lo = mid + 1;
            else hi = mid - 1;
        }
        return false;
    }

    void checkProcess(int pid) {
        if (isAuthorized(pid))
            cout << "  → PID:" << pid << " - AUTHORIZED ✓\n";
        else
            cout << "  → PID:" << pid << " - NOT AUTHORIZED ✗ (blocked!)\n";
    }
};

// ============================================================
//  FEATURE 5: PRIORITY SORTER using Max-Heap (priority_queue)
//  Real-world analog: Linux nice values / Windows thread priority
//  Why Max-Heap? O(log n) insert, O(1) get highest priority
// ============================================================
class PrioritySorter {
private:
    priority_queue<Process> maxHeap; // max-heap by priority

public:
    void addProcess(Process p) {
        maxHeap.push(p);
        cout << "  → PID:" << p.pid << " (" << p.name
             << ") enqueued with priority " << p.priority << "\n";
    }

    Process getHighestPriority() {
        if (maxHeap.empty())
            throw runtime_error("Priority queue is empty!");
        Process p = maxHeap.top();
        maxHeap.pop();
        cout << "  → Executing highest priority process: PID:" << p.pid
             << " (" << p.name << ") priority=" << p.priority << "\n";
        return p;
    }

    bool isEmpty() { return maxHeap.empty(); }
};

// ============================================================
//  FEATURE 6 & 7: PROCESS MAP (Graph) + QUICK RELEASE (Topo Sort)
//  Real-world analog: Linux's process tree, Windows job objects
//  Why Graph? Models "Process A depends on Process B" relationships
//  Topological Sort → find correct order to kill dependent processes
// ============================================================
class ProcessMap {
private:
    unordered_map<int, vector<int>> adjList; // pid -> list of pids it depends on
    unordered_map<int, string> processNames;

    // DFS-based topological sort
    void dfs(int pid, unordered_map<int, bool>& visited, stack<int>& topoStack) {
        visited[pid] = true;
        for (int dep : adjList[pid]) {
            if (!visited[dep])
                dfs(dep, visited, topoStack);
        }
        topoStack.push(pid);
    }

public:
    void addProcess(int pid, string name) {
        adjList[pid]; // initialize empty adjacency list
        processNames[pid] = name;
        cout << "  → PID:" << pid << " (" << name << ") added to Process Map.\n";
    }

    // "A depends on B" means A can't run without B
    void addDependency(int fromPID, int toPID) {
        adjList[fromPID].push_back(toPID);
        cout << "  → Dependency: PID:" << fromPID << " (" << processNames[fromPID]
             << ") depends on PID:" << toPID << " (" << processNames[toPID] << ")\n";
    }

    void displayMap() {
        cout << "  --- Process Dependency Map ---\n";
        for (auto& [pid, deps] : adjList) {
            cout << "  PID:" << pid << " (" << processNames[pid] << ") → depends on: ";
            if (deps.empty()) cout << "[none]";
            for (int d : deps) cout << "PID:" << d << " ";
            cout << "\n";
        }
    }

    // FEATURE 7: Quick Release - topological order to safely terminate
    void quickRelease(int startPID) {
        cout << "  --- Quick Release Order for PID:" << startPID << " ---\n";
        unordered_map<int, bool> visited;
        stack<int> topoStack;

        // Run DFS from the target process
        dfs(startPID, visited, topoStack);

        cout << "  Release sequence: ";
        while (!topoStack.empty()) {
            int pid = topoStack.top(); topoStack.pop();
            cout << "PID:" << pid << "(" << processNames[pid] << ") ";
        }
        cout << "\n  ✓ All resources freed in safe dependency order.\n";
    }
};

// ============================================================
//  FEATURE 8: CORE BALANCER using Min-Heap
//  Real-world analog: Linux SMP load balancer, Windows NUMA scheduler
//  Why Min-Heap? Always assign to core with LEAST load in O(log n)
// ============================================================
struct CPUCore {
    int coreId;
    int currentLoad; // number of tasks currently assigned

    bool operator>(const CPUCore& other) const {
        return currentLoad > other.currentLoad; // min-heap
    }
};

class CoreBalancer {
private:
    // min-heap: core with least load is always on top
    priority_queue<CPUCore, vector<CPUCore>, greater<CPUCore>> minHeap;
    int numCores;

public:
    CoreBalancer(int cores) : numCores(cores) {
        for (int i = 0; i < cores; i++) {
            minHeap.push({i, 0});
        }
        cout << "  → Core Balancer initialized with " << cores << " CPU cores.\n";
    }

    void assignProcess(Process p) {
        if (minHeap.empty()) throw runtime_error("No CPU cores available!");
        CPUCore leastLoaded = minHeap.top();
        minHeap.pop();

        cout << "  → PID:" << p.pid << " (" << p.name
             << ") assigned to Core #" << leastLoaded.coreId
             << " (load was " << leastLoaded.currentLoad << ")\n";

        leastLoaded.currentLoad++;
        minHeap.push(leastLoaded);
    }

    void displayCoreLoads() {
        // Copy heap to show all cores
        auto tempHeap = minHeap;
        cout << "  --- CPU Core Loads ---\n";
        vector<CPUCore> cores;
        while (!tempHeap.empty()) {
            cores.push_back(tempHeap.top());
            tempHeap.pop();
        }
        sort(cores.begin(), cores.end(), [](const CPUCore& a, const CPUCore& b){
            return a.coreId < b.coreId;
        });
        for (auto& c : cores)
            cout << "  Core #" << c.coreId << ": " << c.currentLoad << " tasks\n";
    }
};

// ============================================================
//  MAIN DEMO - Shows all 8 features working together
// ============================================================
int main() {
    cout << "\n";
    cout << "╔══════════════════════════════════════════════════════╗\n";
    cout << "║         ThreadOS - Virtual OS Thread Registry        ║\n";
    cout << "║      B.Tech CSE 2025-29 | DSA Semester II | Q.48    ║\n";
    cout << "╚══════════════════════════════════════════════════════╝\n\n";

    // ---- Sample Processes ----
    Process p1 = {101, "System Kernel",  10, 512, "running"};
    Process p2 = {205, "Chrome Browser",  5, 256, "running"};
    Process p3 = {312, "Music Player",    2,  64, "waiting"};
    Process p4 = {418, "Antivirus Scan",  7, 128, "running"};
    Process p5 = {523, "Backup Service",  3,  32, "waiting"};

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 1: TASK DATABASE (AVL Tree) ━━━━\n";
    TaskDatabase db;
    db.addProcess(p1);
    db.addProcess(p2);
    db.addProcess(p3);
    db.addProcess(p4);
    db.addProcess(p5);
    cout << "\n";
    db.displayAll();
    Process* found = db.findProcess(312);
    if (found) cout << "\n  Search result: Found '" << found->name << "' (PID:312)\n";
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 2: CONTEXT SWITCH (Stack) ━━━━\n";
    ContextSwitcher ctx;
    ctx.saveState({205, "Chrome Browser", 4520, {1, 0, 255, 42}});
    ctx.saveState({312, "Music Player",   1800, {0, 1, 100, 7}});
    cout << "  (Chrome paused, Music Player paused → running Antivirus)\n";
    cout << "  Antivirus done → restoring...\n";
    ctx.restoreState(); // Music Player resumes
    ctx.restoreState(); // Chrome resumes
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 3: PROCESSOR LINE (Queue) ━━━━\n";
    ProcessorLine cpuQueue;
    cpuQueue.enqueue(p3);
    cpuQueue.enqueue(p5);
    cpuQueue.enqueue(p2);
    cout << "  Queue size: " << cpuQueue.size() << " processes waiting\n";
    cpuQueue.dequeue();
    cpuQueue.dequeue();
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 4: TASK CHECK (Binary Search) ━━━━\n";
    TaskChecker checker;
    checker.addAuthorized(101);
    checker.addAuthorized(205);
    checker.addAuthorized(418);
    checker.checkProcess(205); // authorized
    checker.checkProcess(999); // not authorized
    checker.checkProcess(101); // authorized
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 5: PRIORITY SORTER (Max-Heap) ━━━━\n";
    PrioritySorter scheduler;
    scheduler.addProcess(p3); // priority 2
    scheduler.addProcess(p5); // priority 3
    scheduler.addProcess(p2); // priority 5
    scheduler.addProcess(p4); // priority 7
    scheduler.addProcess(p1); // priority 10
    cout << "  Executing in priority order:\n";
    while (!scheduler.isEmpty()) {
        scheduler.getHighestPriority();
    }
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 6: PROCESS MAP (Graph) ━━━━\n";
    ProcessMap pmap;
    pmap.addProcess(101, "System Kernel");
    pmap.addProcess(205, "Chrome Browser");
    pmap.addProcess(312, "Music Player");
    pmap.addProcess(418, "Antivirus Scan");
    pmap.addProcess(523, "Backup Service");
    // Chrome depends on Kernel; Antivirus depends on Kernel; Backup depends on Antivirus
    pmap.addDependency(205, 101);
    pmap.addDependency(312, 101);
    pmap.addDependency(418, 101);
    pmap.addDependency(523, 418);
    cout << "\n";
    pmap.displayMap();
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 7: QUICK RELEASE (Topological Sort) ━━━━\n";
    pmap.quickRelease(523); // Terminate Backup Service safely
    cout << "\n";

    // ─────────────────────────────────────────────
    cout << "━━━━ FEATURE 8: CORE BALANCER (Min-Heap) ━━━━\n";
    CoreBalancer balancer(4); // 4 CPU cores
    balancer.assignProcess(p1);
    balancer.assignProcess(p2);
    balancer.assignProcess(p3);
    balancer.assignProcess(p4);
    balancer.assignProcess(p5);
    cout << "\n";
    balancer.displayCoreLoads();

    cout << "\n╔══════════════════════════════════════════════════════╗\n";
    cout << "║         ThreadOS Demo Complete! All 8 Features OK    ║\n";
    cout << "╚══════════════════════════════════════════════════════╝\n\n";

    return 0;
}