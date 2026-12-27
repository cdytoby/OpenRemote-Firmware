from studio.irdb.build_progress import build_progress
from studio.jobs.factory_job import factory_job
from studio.jobs.transfer_job import transfer_job


def is_busy():
    # Deliberately does NOT test USB_LOCK.locked(): a worker that died while
    # holding it would pin this True forever and stop the app ever exiting.
    # Liveness is judged from the jobs themselves instead.
    return build_progress.is_running() or factory_job.is_running() or transfer_job.is_running()
