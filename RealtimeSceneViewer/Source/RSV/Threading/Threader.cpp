#include <RSV/Threading/Threader.h>

using namespace rsv;

Threader::Threader()
{
	init();
}

Threader::~Threader()
{
    {
        lock_guard<mutex> lock(queueMutex);
        stopping = true;

        //Tasks that never started are dropped so closing the app doesnt wait on every queued load
        taskQueue = {};
    }

    condition.notify_all();

    for (thread& worker : workerThreads)
    {
        if (worker.joinable())
            worker.join();
    }
}

void Threader::init()
{
	maxThreads = thread::hardware_concurrency();
	if(maxThreads == 0) //just in case the func fails
		maxThreads = 4;

    workerThreads.reserve(maxThreads);
    for (unsigned int i = 0; i < maxThreads; i++)
    {
        workerThreads.emplace_back
        (
            &Threader::workerLoop, this
        );
    }
}

void Threader::workerLoop()
{
    while (true)
    {
        function<void()> task;
        {
            unique_lock<mutex> lock(queueMutex);

            condition.wait(lock, [this]
                {
                    return stopping || !taskQueue.empty();
                });

            if (stopping && taskQueue.empty())
                return;

            task = move(taskQueue.front());
            taskQueue.pop();
        }

        try
        {
            task();
        }
        catch (const exception& e)
        {
            cerr << "Task exception: "
                << e.what() << '\n';
        }
        catch (...)
        {
            cerr << "Unknown task exception\n";
        }
    }
}

void Threader::onTaskComplete()
{
    lock_guard<mutex> lock(queueMutex);

    completedTasks++;

    if (completedTasks == totalTasks)
    {
        totalTasks = 0;
        completedTasks = 0;
    }
}

void Threader::addTask(function<void()> task)
{
    {
        lock_guard<mutex> lock(queueMutex);

        if (stopping)
            throw runtime_error
            (
                "Cannot add tasks to a stopping Threader."
            );

        totalTasks++;

		cout << "[THREADER] Adding task. Total tasks: " << totalTasks.load() << endl;

        taskQueue.push
        (
            [this, task = move(task)]()
            {
                try
                {
                    task();
                }
                catch (...)
                {
                    onTaskComplete();
                    throw;
                }

                onTaskComplete();
            }
        );
    }

    condition.notify_one();
}

float Threader::getProgress() const
{
    lock_guard<mutex> lock(queueMutex);

    int total = totalTasks.load();

    //The counters reset once a batch finishes, so nothing pending means done
    if (total == 0)
        return 1.0f;

    return static_cast<float>(completedTasks.load()) / total;
}