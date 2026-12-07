#pragma once 

#include <iostream>
#include <thread>
#include <vector>
#include <queue>
#include <functional>
#include <mutex>
#include <condition_variable>
#include <stdexcept>
#include <atomic>

using namespace std;

namespace rsv
{
	/*
	*	This class is a singleton, no need to instantiate it and can be called anywhere
	*	Example of an instance call and giving it a func to thread:
	* 
	*	Threader::getInstance().addTask([]()
	*	{
	*		someFunction(0, 100, someOtherVar);
	*	});
	* 
	*	DISCLAIMER: If you pass a func that uses references or pointers in its arguments, make sure to not change them
	*	The Threader will keep the reference and if the var changes mid thread then itll probably break 
	* 
	*	The getProgress() func only returns a 0 - 1 float based on the number of completed threads vs total current threads
	*	Its pretty simple but a more accurate progress report needs to manually have progress math in every func you pass it 
	*	So this is just a general ver instead of that hassle 
	*/

	class Threader
	{
		private:
			unsigned int maxThreads;

			vector<thread> workerThreads;
			queue<function<void()>> taskQueue;
			mutable mutex queueMutex;
			condition_variable condition;

			atomic<int> totalTasks = 0;
			atomic<int> completedTasks = 0;

			bool stopping = false;

			void init();
			void workerLoop();
			void onTaskComplete();

		public:
			Threader(); 
			~Threader();
			static Threader& getInstance()
			{
				static Threader instance;
				return instance;
			}

			void addTask(function<void()> task);
			float getProgress() const;
			bool hasActiveTasks() const
			{
				lock_guard<mutex> lock(queueMutex);
				return totalTasks.load() > completedTasks.load();
			}
			unsigned int getMaxThreads() const 
			{ 
				return maxThreads; 
			}
			int getCompletedTasks() const
			{
				return completedTasks.load();
			}
			int getTotalTasks() const
			{
				return totalTasks.load();
			}
	};
}