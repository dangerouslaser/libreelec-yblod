//! Pipelines (and FSR 1's plane) made on a thread of their own, at low
//! priority, so that the thread submitting frames never compiles a variant,
//! loads one from the pipeline cache or allocates the plane. The engine asks
//! for what a frame would need (Maker::ask) and takes what is done at its
//! next frame (Maker::done); until then the frame keeps a variant it has.

use crate::device::Device;
use crate::gpu::{DeviceBuffer, Pipeline};
use ash::vk;
use std::collections::HashSet;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc;
use std::sync::Arc;

/// Where a made pipeline goes in the engine.
#[derive(Clone, Debug, PartialEq, Eq, Hash)]
pub enum Made {
    /// Engine::pack[i]
    Pack(usize),
    /// Engine::pack_map, by its key
    Map((bool, usize, bool, u32)),
    /// Engine::pack_scaled, by its spec constants
    Scaled(Vec<(u32, u32)>),
    /// Engine::fsr_easu
    Easu,
    /// Engine::fsr_luma (a job's push_bytes: its size in bytes)
    EasuLuma,
}

/// What a job made.
pub enum Thing {
    Pipeline(Pipeline),
    Buffer(DeviceBuffer),
}

impl Thing {
    pub fn destroy(&self, d: &Device) {
        match self {
            Thing::Pipeline(p) => p.destroy(d),
            Thing::Buffer(b) => b.destroy(d),
        }
    }
}

pub struct Job {
    pub made: Made,
    pub shader: &'static str,
    pub bindings: Vec<vk::DescriptorType>,
    pub push_bytes: u32,
    pub spec: Vec<(u32, u32)>,
}

type Outcome = (Made, crate::device::Result<Thing>, f64);

pub struct Maker {
    jobs: Option<mpsc::Sender<Job>>,
    stopping: Arc<AtomicBool>,
    results: mpsc::Receiver<Outcome>,
    thread: Option<std::thread::JoinHandle<()>>,
    /// asked for and not yet taken
    asked: HashSet<Made>,
    /// made without success: not asked for again (the frame that needs one
    /// makes it itself and reports the error)
    failed: HashSet<Made>,
}

impl Maker {
    pub fn new(d: Arc<Device>) -> Maker {
        let (jobs, rx) = mpsc::channel::<Job>();
        let (tx, results) = mpsc::channel();
        let stopping = Arc::new(AtomicBool::new(false));
        let stop = stopping.clone();
        let thread = std::thread::Builder::new()
            .name("dvvk-pipelines".into())
            .spawn(move || {
                // the lowest priority: the frames' threads come first
                unsafe { libc::setpriority(libc::PRIO_PROCESS, libc::gettid() as libc::id_t, 19) };
                let mut next = rx.recv().ok();
                while let Some(job) = next {
                    if stop.load(Ordering::Relaxed) {
                        break;
                    }
                    let start = std::time::Instant::now();
                    let p = if job.made == Made::EasuLuma {
                        DeviceBuffer::new(&d, u64::from(job.push_bytes)).map(Thing::Buffer)
                    } else {
                        Pipeline::new_deferred(&d, job.shader, &job.bindings, job.push_bytes, &job.spec)
                            .map(Thing::Pipeline)
                    };
                    if tx.send((job.made, p, start.elapsed().as_secs_f64() * 1000.0)).is_err() {
                        break;
                    }
                    next = match rx.try_recv() {
                        Ok(job) => Some(job),
                        Err(mpsc::TryRecvError::Empty) => {
                            // what was made goes into the cache's file
                            d.save_pipeline_cache();
                            rx.recv().ok()
                        }
                        Err(mpsc::TryRecvError::Disconnected) => None,
                    };
                }
            })
            .ok();
        Maker {
            jobs: thread.as_ref().map(|_| jobs),
            stopping,
            results,
            thread,
            asked: HashSet::new(),
            failed: HashSet::new(),
        }
    }

    /// Whether `made` can be asked for (not asked yet, not failed, a thread).
    pub fn askable(&self, made: &Made) -> bool {
        self.jobs.is_some() && !self.asked.contains(made) && !self.failed.contains(made)
    }

    pub fn ask(&mut self, job: Job) {
        if !self.askable(&job.made) {
            return;
        }
        self.asked.insert(job.made.clone());
        if let Some(jobs) = &self.jobs {
            if jobs.send(job).is_err() {
                self.jobs = None;
            }
        }
    }

    /// What was made since the last call.
    pub fn done(&mut self) -> Vec<(Made, Thing, f64)> {
        let mut out = Vec::new();
        while let Ok((made, p, ms)) = self.results.try_recv() {
            self.asked.remove(&made);
            match p {
                Ok(p) => out.push((made, p, ms)),
                Err(e) => {
                    eprintln!("dvvk pipelines: {made:?} not made ({e})");
                    self.failed.insert(made);
                }
            }
        }
        out
    }

    /// Stops the thread; what it made and nobody took is destroyed.
    pub fn stop(&mut self, d: &Device) {
        self.stopping.store(true, Ordering::Relaxed);
        self.jobs = None;
        if let Some(t) = self.thread.take() {
            let _ = t.join();
        }
        for (_, p, _) in self.done() {
            p.destroy(d);
        }
    }
}
