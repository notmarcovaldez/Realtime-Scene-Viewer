#include <RSV/Threading/Threader.h>

using namespace rsv;

Threader::Threader()
{
	init();
}

Threader::~Threader()
{
    {
        std::lock_guard<std::mutex> lock(queueMutex);
        stopping = true;

        //Tasks that never started are dropped so closing the app doesnt wait on every queued load
        taskQueue = {};
    }

    condition.notify_all();

    for (std::thread& worker : workerThreads)
    {
        if (worker.joinable())
            worker.join();
    }
}

void Threader::init()
{
	maxThreads = std::thread::hardware_concurrency();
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
        std::function<void()> task;
        {
            std::unique_lock<std::mutex> lock(queueMutex);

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
        catch (const std::exception& e)
        {
            std::cerr << "Task exception: "
                << e.what() << '\n';
        }
        catch (...)
        {
            std::cerr << "Unknown task exception\n";
        }
    }
}

void Threader::onTaskComplete()
{
    std::lock_guard<std::mutex> lock(queueMutex);

    completedTasks++;

    if (completedTasks == totalTasks)
    {
        totalTasks = 0;
        completedTasks = 0;
    }
}

void Threader::addTask(std::function<void()> task)
{
    {
        std::lock_guard<std::mutex> lock(queueMutex);

        if (stopping)
            throw std::runtime_error
            (
                "Cannot add tasks to a stopping Threader."
            );

        totalTasks++;

        std::cout << "[THREADER] Adding task. Total tasks: " << totalTasks.load() << std::endl;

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
    std::lock_guard<std::mutex> lock(queueMutex);

    int total = totalTasks.load();

    //The counters reset once a batch finishes, so nothing pending means done
    if (total == 0)
        return 1.0f;

    return static_cast<float>(completedTasks.load()) / total;
}