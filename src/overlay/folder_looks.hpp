#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <exception>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "background_work.hpp"

namespace vkBasalt
{
    template <typename Found>
    class FolderLooks
    {
    public:
        using Look = std::function<Found(const std::string& folder, const std::function<bool()>& stopped)>;

        FolderLooks()                              = default;
        FolderLooks(const FolderLooks&)            = delete;
        FolderLooks& operator=(const FolderLooks&) = delete;

        ~FolderLooks()
        {
            for (const Running& each : running)
                each.stopped->store(true);
        }

        void start(const std::string& folder, Look look)
        {
            if (looking(folder))
                return;
            Running started{folder, std::make_shared<std::atomic<bool>>(false), {}};
            try
            {
                BackgroundWork& work = BackgroundWork::instance();
                started.found        = std::async(std::launch::async, [look = std::move(look), folder, stopped = started.stopped, &work] {
                    const BackgroundWork::Running counted(work);
                    return look(folder, [&] { return stopped->load() || counted.stopped(); });
                });
            }
            catch (const std::system_error&)
            {
                std::promise<Found> refused;
                refused.set_exception(std::current_exception());
                started.found = refused.get_future();
            }
            running.push_back(std::move(started));
        }

        void stop(const std::string& folder)
        {
            for (Running& each : running)
                if (each.folder == folder)
                {
                    each.stopped->store(true);
                    abandoned.push_back(std::move(each.found));
                }
            std::erase_if(running, [&](const Running& each) { return each.folder == folder; });
        }

        bool looking(const std::string& folder) const
        {
            return std::any_of(running.begin(), running.end(), [&](const Running& each) { return each.folder == folder; });
        }

        std::vector<Found> takeFinished()
        {
            std::vector<Found> all;
            for (auto each = running.begin(); each != running.end();)
            {
                if (!finished(each->found))
                {
                    ++each;
                    continue;
                }
                all.push_back(resultOf(*each));
                each = running.erase(each);
            }
            std::erase_if(abandoned, finished);
            return all;
        }

    private:
        struct Running
        {
            std::string                        folder;
            std::shared_ptr<std::atomic<bool>> stopped;
            std::future<Found>                 found;
        };

        static bool finished(const std::future<Found>& found)
        {
            return found.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
        }

        static Found resultOf(Running& done)
        {
            try
            {
                return done.found.get();
            }
            catch (const std::exception& e)
            {
                Found failed;
                failed.folder  = done.folder;
                failed.problem = done.folder + " cannot be read: " + e.what();
                return failed;
            }
        }

        std::vector<Running>            running;
        std::vector<std::future<Found>> abandoned;
    };
}
